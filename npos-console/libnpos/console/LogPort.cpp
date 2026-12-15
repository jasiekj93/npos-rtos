#include "LogPort.hpp"

#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/sys/log/Api.hpp>
#include <libnpos/sys/log/msg/Syslog.hpp>
#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/console/utils/Text.hpp>

using namespace npos;
using namespace npos::console;

LogPort::LogPort(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt& messageQueue,
    Terminal& terminal, Priority priority)
    : kernel::ipc::Port(name, stack, messageQueue, priority)
    , terminal(terminal)
{
}

void LogPort::process()
{
    sys::log::recipient = getId();

    for(;;)
    {
        kernel::ipc::Message* message = nullptr;
        receive(&message);
        handle(*message);
        respond(message);
    }
}

void LogPort::handle(kernel::ipc::Message& message)
{
    if(message.type != sys::log::msg::Type::SYSLOG)
    {
        message.output.status = kernel::ipc::Message::MESSAGE_NOT_SUPPORTED;
        return;
    }

    auto& request = static_cast<sys::log::msg::Syslog&>(message);

    Source source;
    findSource(request.sender, source);

    while(not terminal.log(request.getLevel(), etl::string_view(source.c_str(), source.size()),
        request.getMessage(), request.getOverflow()))
    {
        kernel::nps::Scheduler::sleep(RETRY_TICKS);
    }

    message.output.status = 0;
}

void LogPort::findSource(kernel::ipc::PortId sender, Source& source)
{
    if(sys::lookup::api::findName(sender, source) == sys::lookup::msg::SUCCESS)
        return;

    auto port = utils::text::printPort(sender);
    source.assign(port.c_str(), port.size());
}
