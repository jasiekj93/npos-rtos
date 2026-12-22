#include "UartIntBuffered.hpp"

#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/sys/Sleep.hpp>

using namespace npos;
using namespace npos::driver;
using namespace npos::driver::port;

UartIntBuffered::UartIntBuffered(etl::string_view name, hal::UartInterrupt& uart, etl::span<uint32_t> stack, 
    MessageQueueInt& messageQueue, Priority priority, RxQueueInt& rxQueue, RxBufferInt rxBuffer)
    : kernel::ipc::Port(name, stack, messageQueue, priority)
    , uart(uart)
    , rxInterrupt()
    , txInterrupt()
    , txRequest(nullptr)
    , closeRequest(nullptr)
    , rxQueue(rxQueue)
    , rxBuffer(rxBuffer)
{
}

void UartIntBuffered::process()
{
    auto result = sys::lookup::api::registerDevice(name, 0);

    if(result != sys::lookup::msg::Status::SUCCESS)
        return;

    kernel::ipc::Message* message = nullptr;

    while(true)
    {
        if(transmitting and txInterrupt.handled)
            processTransmitComplete();
        if(receiving and rxInterrupt.handled)
            processReceiveComplete();

        if(owner != kernel::ipc::NULL_PORT and closeRequest == nullptr and not receiving)
            startReceive();

        if(tryReceive(&message))
            handle(*message);
        else
            sys::sleep(1); //owner może wysłać tylko jeden request na raz
    }
}

void UartIntBuffered::processTransmitComplete()
{
    uart.clearInterruptHandler(hal::UartInterrupt::Channel::TRANSMIT);

    if(txInterrupt.code == hal::UartInterrupt::Event::TRANSMIT_COMPLETE)
        txRequest->setStatus(sys::dev::Status::SUCCESS);
    else
        txRequest->setStatus(sys::dev::Status::DEVICE_ERROR);

    respond(txRequest);
    txRequest = nullptr;
    transmitting = false;

    if(closeRequest != nullptr)
        close();
}

void UartIntBuffered::processReceiveComplete()
{
    uart.clearInterruptHandler(hal::UartInterrupt::Channel::RECEIVE);
    receiving = false;

    // On error the HAL may still report the bytes received before it
    size_t received = rxInterrupt.value;
    size_t size = etl::min<size_t>(received, rxBuffer.size());

    if(rxQueue.available() < size)
    {
        size_t toReject = size - rxQueue.available();
        for(size_t i = 0; i < toReject; i++)
            rxQueue.pop();
    }

    etl::for_each_n(rxBuffer.begin(), size, [&](auto c) { 
        rxQueue.push(c); 
    });

    if(rxInterrupt.code != hal::UartInterrupt::Event::RECEIVE_COMPLETE)
        rxError = true;
}

void UartIntBuffered::handle(kernel::ipc::Message& message)
{
    switch(message.type)
    {
    case sys::dev::msg::Type::OPEN:
        onOpen(static_cast<sys::dev::msg::Open&>(message));
        break;
    case sys::dev::msg::Type::CLOSE:
        onClose(static_cast<sys::dev::msg::Close&>(message));
        break;
    case sys::dev::msg::Type::TRANSCIEVER:
        onTransciever(static_cast<sys::dev::msg::Transciever&>(message));
        break;
    default:
        message.output.status = sys::dev::Status::NOT_SUPPORTED;
        respond(&message);
        break;
    }
}

void UartIntBuffered::onOpen(sys::dev::msg::Open& request)
{
    if(owner == request.sender)
        return respond(&request.setStatus(sys::dev::Status::ALREADY_OPENED));

    if(owner != kernel::ipc::NULL_PORT)
        return respond(&request.setStatus(sys::dev::Status::LOCKED));

    if(not uart.init())
        return respond(&request.setStatus(sys::dev::Status::INIT_FAILURE));

    rxQueue.clear();
    rxError = false;

    if(not startReceive())
    {
        uart.deinit();
        return respond(&request.setStatus(sys::dev::Status::INIT_FAILURE));
    }

    owner = request.sender;
    request.setStatus(sys::dev::Status::SUCCESS).setOpened({ getId(), 0 });
    respond(&request);
}

void UartIntBuffered::onClose(sys::dev::msg::Close& request)
{
    if(owner == kernel::ipc::NULL_PORT)
        return respond(&request.setStatus(sys::dev::Status::NOT_INITIALIZED));

    if(owner != request.sender)
        return respond(&request.setStatus(sys::dev::Status::LOCKED));

    closeRequest = &request;

    // Pending receive is aborted by deinit(), so only an ongoing transmit has to be waited for
    if(not transmitting)
        close();
}

void UartIntBuffered::onTransciever(sys::dev::msg::Transciever& request)
{
    if(owner == kernel::ipc::NULL_PORT)
        return respond(&request.setStatus(sys::dev::Status::NOT_INITIALIZED));

    if(owner != request.sender)
        return respond(&request.setStatus(sys::dev::Status::LOCKED));

    if(request.getOperation() == sys::dev::msg::Transciever::Operation::READ)
        return onRead(request);
    else if(request.getOperation() == sys::dev::msg::Transciever::Operation::WRITE)
        return onWrite(request);
    else
    {
        request.setStatus(sys::dev::Status::INVALID_OPERATION);
        respond(&request);
    }
}

void UartIntBuffered::onRead(sys::dev::msg::Transciever& request)
{
    auto buffer = request.getOutputBuffer();
    size_t size = etl::min<size_t>(buffer.size(), rxQueue.size());

    etl::for_each_n(buffer.begin(), size, [&](auto& c) { 
        c = rxQueue.front(); 
        rxQueue.pop();
    });

    // The error is reported once, by a read that finds no data: the data received before it is read first
    if(rxError and size == 0)
    {
        rxError = false;
        request.setStatus(sys::dev::Status::DEVICE_ERROR).setOutputLength(size);
    }
    else
        request.setStatus(sys::dev::Status::SUCCESS).setOutputLength(size);

    respond(&request);
}

void UartIntBuffered::onWrite(sys::dev::msg::Transciever& request)
{
    if(txRequest != nullptr)
        return respond(&request.setStatus(sys::dev::Status::BUSY));

    if(request.getInputBuffer().empty())
        return respond(&request.setStatus(sys::dev::Status::SUCCESS));

    txRequest = &request;

    if(not startTransmit())
    {
        txRequest = nullptr;
        respond(&request.setStatus(sys::dev::Status::DEVICE_ERROR));
    }
}

bool UartIntBuffered::startReceive()
{
    rxInterrupt.handled = false;
    uart.setInterruptHandler(&rxInterrupt, hal::UartInterrupt::Channel::RECEIVE);
    receiving = uart.receiveIt(rxBuffer.data(), rxBuffer.size());

    if(not receiving)
        uart.clearInterruptHandler(hal::UartInterrupt::Channel::RECEIVE);

    return receiving;
}

bool UartIntBuffered::startTransmit()
{
    txInterrupt.handled = false;
    uart.setInterruptHandler(&txInterrupt, hal::UartInterrupt::Channel::TRANSMIT);
    auto buffer = txRequest->getInputBuffer();
    transmitting = uart.transmitIt(buffer.data(), buffer.size());

    if(not transmitting)
        uart.clearInterruptHandler(hal::UartInterrupt::Channel::TRANSMIT);

    return transmitting;
}

void UartIntBuffered::close()
{
    uart.clearInterruptHandler(hal::UartInterrupt::Channel::RECEIVE);
    uart.clearInterruptHandler(hal::UartInterrupt::Channel::TRANSMIT);
    uart.deinit();

    receiving = false;
    transmitting = false;
    rxQueue.clear();
    rxError = false;
    owner = kernel::ipc::NULL_PORT;

    closeRequest->setStatus(sys::dev::Status::SUCCESS);
    respond(closeRequest);
    closeRequest = nullptr;
}
