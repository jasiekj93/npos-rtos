#include "UartBuffered.hpp"

#include <libnpos/kernel/nps/Scheduler.hpp>

using namespace npos;
using namespace npos::driver;
using namespace npos::driver::handler;

UartBuffered::UartBuffered(etl::string_view name, hal::UartInterrupt& uart, RxBufferInt& rx, etl::span<uint8_t> chunk,
                           etl::span<uint32_t> stack, kernel::nps::Fiber::Priority priority)
    : Handler(name)
    , uart(uart)
    , rx(rx)
    , chunk(chunk)
    , receiver(name, stack, &UartBuffered::receiverEntry, this, priority)
{
}

bool UartBuffered::accepts(kernel::ipc::Message::Type type) const
{
    return (type == sys::dev::msg::Type::TRANSCIEVER);
}

void UartBuffered::process(kernel::ipc::Message& message)
{
    auto& request = static_cast<sys::dev::msg::Transciever&>(message);

    if(request.getOperation() == sys::dev::msg::Transciever::Operation::READ)
        read(request);
    else if(request.getOperation() == sys::dev::msg::Transciever::Operation::WRITE)
        write(request);
    else
        request.setStatus(sys::dev::Status::INVALID_OPERATION);
}

bool UartBuffered::initialize()
{
    if(not uart.init())
        return false;

    rx.clear();
    dropped = 0;
    event = Interrupt();
    transmitting = false;

    uart.setInterruptHandler(&event);
    opened = true;

    if(not startReception())
    {
        opened = false;
        uart.clearInterruptHandler();
        uart.deinit();
        return false;
    }

    return true;
}

void UartBuffered::deinitialize()
{
    opened = false;
    receiving = false;
    uart.clearInterruptHandler();
    uart.deinit();
}

void UartBuffered::receiverEntry(void* handler)
{
    static_cast<UartBuffered*>(handler)->receiverLoop();
}

void UartBuffered::receiverLoop()
{
    for(;;)
    {
        kernel::nps::Scheduler::waitForEvent(event.handled);

        auto code = event.code;
        auto value = event.value;
        event.handled = false;

        if(opened)
            onEvent(code, value);
    }
}

void UartBuffered::onEvent(Interrupt::Code code, Interrupt::Value value)
{
    if(code == hal::UartInterrupt::Event::RECEIVE_COMPLETE)
    {
        receiving = false;
        store(etl::min(static_cast<size_t>(value), chunk.size()));
        startReception();
    }
    else if(code == hal::UartInterrupt::Event::TRANSMIT_COMPLETE)
    {
        if(transmitting)
        {
            transmitStatus = sys::dev::Status::SUCCESS;
            transmitDone = true;
        }
    }
    else if(transmitting)
    {
        transmitStatus = sys::dev::Status::DEVICE_ERROR;
        transmitDone = true;
    }
    else
    {
        // An error of the reception, the UART doesn't receive any more until it is started again.
        receiving = false;
        startReception();
    }
}

bool UartBuffered::startReception()
{
    receiving = uart.receiveIt(chunk.data(), chunk.size());
    return receiving;
}

void UartBuffered::store(size_t count)
{
    for(size_t i = 0; i < count; i++)
    {
        if(rx.full())
            dropped++;

        rx.push(chunk[i]);
    }
}

void UartBuffered::read(sys::dev::msg::Transciever& request)
{
    // Starting it failed earlier (e.g. the UART was busy), try again.
    if(not receiving)
        startReception();

    auto buffer = request.getOutputBuffer();
    size_t length = etl::min(static_cast<size_t>(request.getInputLength()), buffer.size());
    size_t count = 0;

    while(count < length and not rx.empty())
    {
        buffer[count++] = rx.front();
        rx.pop();
    }

    request.setStatus(sys::dev::Status::SUCCESS).setOutputLength(count);
}

void UartBuffered::write(sys::dev::msg::Transciever& request)
{
    auto buffer = request.getInputBuffer();

    transmitDone = false;
    transmitStatus = sys::dev::Status::DEVICE_ERROR;
    transmitting = true;

    if(not uart.transmitIt(buffer.data(), buffer.size()))
    {
        transmitting = false;
        return void(request.setStatus(sys::dev::Status::DEVICE_ERROR).setOutputLength(0));
    }

    kernel::nps::Scheduler::waitForEvent(transmitDone);
    transmitting = false;

    if(transmitStatus == sys::dev::Status::SUCCESS)
        request.setStatus(sys::dev::Status::SUCCESS).setOutputLength(request.getInputLength());
    else
        request.setStatus(sys::dev::Status::DEVICE_ERROR).setOutputLength(0);
}
