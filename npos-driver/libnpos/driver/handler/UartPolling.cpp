#include "UartPolling.hpp"

using namespace npos;
using namespace npos::driver;
using namespace npos::driver::handler;

UartPolling::UartPolling(etl::string_view name, hal::UartPolling& uart)
    : Handler(name)
    , uart(uart)
{
}

bool UartPolling::accepts(kernel::ipc::Message::Type type) const
{
    return (type == sys::dev::msg::Type::TRANSCIEVER);
}

void UartPolling::process(kernel::ipc::Message& message)
{
    auto& request = static_cast<sys::dev::msg::Transciever&>(message);

    if(request.getOperation() == sys::dev::msg::Transciever::Operation::READ)
        return read(request);
    else if(request.getOperation() == sys::dev::msg::Transciever::Operation::WRITE)
        return write(request);
    else
        request.setStatus(sys::dev::Status::INVALID_OPERATION);
}

void UartPolling::read(sys::dev::msg::Transciever& request)
{
    auto buffer = request.getOutputBuffer();
    auto result = uart.receive(buffer.data(), request.getInputLength());
    auto status = (result == true ? sys::dev::Status::SUCCESS : sys::dev::Status::DEVICE_ERROR);

    request.setStatus(status).setOutputLength(result ? request.getInputLength() : 0);
}

void UartPolling::write(sys::dev::msg::Transciever& request)
{
    auto buffer = request.getInputBuffer();
    auto result = uart.transmit(buffer.data(), buffer.size());
    auto status = (result == true ? sys::dev::Status::SUCCESS : sys::dev::Status::DEVICE_ERROR);

    request.setStatus(status).setOutputLength(result ? request.getInputLength() : 0);
}

bool UartPolling::initialize()
{
    return uart.init();
}

void UartPolling::deinitialize()
{
    uart.deinit();
}
