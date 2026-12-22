#include "UartInterrupt.hpp"

#include <libnpos/driver/Wfi.hpp>

using namespace npos;
using namespace npos::driver;
using namespace npos::driver::handler;

UartInterrupt::UartInterrupt(etl::string_view name, hal::UartInterrupt& uart)
    : Handler(name)
    , uart(uart)
{
}

bool UartInterrupt::accepts(kernel::ipc::Message::Type type) const
{
    return (type == sys::dev::msg::Type::TRANSCIEVER);
}

void UartInterrupt::process(kernel::ipc::Message& message)
{
    auto& request = static_cast<sys::dev::msg::Transciever&>(message);

    if(request.getOperation() == sys::dev::msg::Transciever::Operation::READ)
    {
        auto buffer = etl::span<uint8_t>(request.getOutputBuffer().data(), request.getInputLength());
        auto result = waitForInterrupt(uart, [buffer, this] { return uart.receiveIt(buffer.data(), buffer.size()); }, hal::UartInterrupt::Channel::RECEIVE);

        if(not result)
            return void(request.setStatus(sys::dev::Status::DEVICE_ERROR).setOutputLength(0));
        else
            return onInterrupt(*result, request);
    }
    else if(request.getOperation() == sys::dev::msg::Transciever::Operation::WRITE)
    {
        auto buffer = request.getInputBuffer();
        auto result = waitForInterrupt(uart, [buffer, this] { return uart.transmitIt(buffer.data(), buffer.size()); }, hal::UartInterrupt::Channel::TRANSMIT);

        if(not result)
            return void(request.setStatus(sys::dev::Status::DEVICE_ERROR).setOutputLength(0));
        else
            return onInterrupt(*result, request); 
    }
    else
        request.setStatus(sys::dev::Status::INVALID_OPERATION);
}

bool UartInterrupt::initialize()
{
    return uart.init();
}

void UartInterrupt::deinitialize()
{
    uart.deinit();
}

void UartInterrupt::onInterrupt(Interrupt& interrupt, sys::dev::msg::Transciever& request)
{
    auto operation = request.getOperation();

    // An event of the other direction or an unknown one is an error, the request must not stay with the default
    // (successful) status.
    if(interrupt.code == hal::UartInterrupt::Event::TRANSMIT_COMPLETE and operation == sys::dev::msg::Transciever::Operation::WRITE)
        request.setStatus(sys::dev::Status::SUCCESS).setOutputLength(request.getInputLength());
    else if(interrupt.code == hal::UartInterrupt::Event::RECEIVE_COMPLETE and operation == sys::dev::msg::Transciever::Operation::READ)
        request.setStatus(sys::dev::Status::SUCCESS).setOutputLength(interrupt.value);
    else
        request.setStatus(sys::dev::Status::DEVICE_ERROR).setOutputLength(0);
}
