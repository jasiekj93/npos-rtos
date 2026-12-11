#include "UartInterrupt.hpp"

#include <libnpos/sys/lookup/Api.hpp>

#include <libnpos/driver/Wfi.hpp>

using namespace npos;
using namespace npos::driver;

UartInterrupt::UartInterrupt(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt& messageQueue, hal::UartInterrupt& uart, Priority priority)
    : kernel::ipc::Port(name, stack, messageQueue, priority)
    , uart(uart)
{
}

void UartInterrupt::process()
{
    sys::lookup::api::registerDevice(getName(), OBJECT_ID);

    for(;;)
    {
        kernel::ipc::Message* message = nullptr;
        receive(&message);
        handle(*message);
        respond(message);
    }
}

void UartInterrupt::handle(kernel::ipc::Message& message)
{
    switch(message.type)
    {
        case sys::dev::msg::Type::OPEN:
            return onOpen(static_cast<sys::dev::msg::Open&>(message));
        case sys::dev::msg::Type::CLOSE:
            return onClose(static_cast<sys::dev::msg::Close&>(message));
        case sys::dev::msg::Type::TRANSCIEVER:
            return onTransciever(static_cast<sys::dev::msg::Transciever&>(message));
        default:
            message.output.status = kernel::ipc::Message::MESSAGE_NOT_SUPPORTED;
            break;
    }
}

void UartInterrupt::onOpen(sys::dev::msg::Open& request)
{
    if(owner == request.sender)
        return void(request.setStatus(sys::dev::Status::ALREADY_OPENED));

    if(owner != kernel::ipc::NULL_PORT)
        return void(request.setStatus(sys::dev::Status::LOCKED));

    if(not uart.init())
        return void(request.setStatus(sys::dev::Status::INIT_FAILURE));
    
    owner = request.sender;
    request.setStatus(sys::dev::Status::SUCCESS).setOpened(npos::kernel::ipc::Oid{ getId(), OBJECT_ID });
}

void UartInterrupt::onClose(sys::dev::msg::Close& request)
{
    if(owner == kernel::ipc::NULL_PORT)
        return void(request.setStatus(sys::dev::Status::NOT_INITIALIZED));

    if(owner != request.sender)
        return void(request.setStatus(sys::dev::Status::LOCKED));

    owner = kernel::ipc::NULL_PORT;
    uart.deinit();
    request.setStatus(sys::dev::Status::SUCCESS);
}

void UartInterrupt::onTransciever(sys::dev::msg::Transciever& request)
{
    if(owner == kernel::ipc::NULL_PORT)
        return void(request.setStatus(sys::dev::Status::NOT_INITIALIZED));

    if(owner != request.sender)
        return void(request.setStatus(sys::dev::Status::LOCKED));

    if(request.getOperation() == sys::dev::msg::Transciever::Operation::READ)
    {
        auto buffer = etl::span<uint8_t>(request.getOutputBuffer().data(), request.getInputLength());
        auto result = waitForInterrupt(uart, [buffer, this] { return uart.receiveIt(buffer.data(), buffer.size()); });

        if(not result)
            return void(request.setStatus(sys::dev::Status::DEVICE_ERROR).setOutputLength(0));
        else
            return onInterrupt(*result, request);
    }
    else if(request.getOperation() == sys::dev::msg::Transciever::Operation::WRITE)
    {
        auto buffer = request.getInputBuffer();
        auto result = waitForInterrupt(uart, [buffer, this] { return uart.transmitIt(buffer.data(), buffer.size()); });

        if(not result)
            return void(request.setStatus(sys::dev::Status::DEVICE_ERROR).setOutputLength(0));
        else
            return onInterrupt(*result, request); 
    }
    else
        request.setStatus(sys::dev::Status::INVALID_OPERATION);
}

void UartInterrupt::onInterrupt(Interrupt& interrupt, sys::dev::msg::Transciever& request)
{
    switch (interrupt.code)
    {
    case hal::UartInterrupt::Event::TRANSMIT_COMPLETE:
    {
        if(request.getOperation() != sys::dev::msg::Transciever::Operation::WRITE)
            break;

        request.setStatus(sys::dev::Status::SUCCESS).setOutputLength(request.getInputLength());
        break;
    }

    case hal::UartInterrupt::Event::RECEIVE_COMPLETE:
    {
        if(request.getOperation() != sys::dev::msg::Transciever::Operation::READ)
            break;

        request.setStatus(sys::dev::Status::SUCCESS).setOutputLength(interrupt.value);
        break;
    }
    
    case hal::UartInterrupt::Event::ERROR:
    {
        request.setStatus(sys::dev::Status::DEVICE_ERROR).setOutputLength(0);
        break;
    }
    default:
        break;
    }
}