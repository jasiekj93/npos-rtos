#include "LogPort.hpp"

#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/sys/log/Api.hpp>
#include <libnpos/sys/log/msg/Syslog.hpp>
#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/console/utils/Text.hpp>

using namespace npos;
using namespace npos::console;

LogPort::LogPort(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt& messageQueue,
    EntryQueueInt& entries, Terminal& terminal, Priority priority)
    : kernel::ipc::Port(name, stack, messageQueue, priority)
    , entries(entries)
    , terminal(terminal)
{
}

void LogPort::process()
{
    sys::log::recipient = getId();

    for(;;)
    {
        kernel::ipc::Message* message = nullptr;

        if(entries.empty())
            receive(&message);
        else if(not tryReceive(&message))
        {
            // Nobody waits for a response, the logs wait for the terminal.
            if(not tryFlush())
                kernel::nps::Scheduler::sleep(RETRY_TICKS);

            continue;
        }

        handle(*message);
        respond(message);
        tryFlush();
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

    if(entries.full())
        flush();

    auto text = request.getMessage();
    auto length = (text.size() < MAX_MESSAGE_LENGTH) ? text.size() : MAX_MESSAGE_LENGTH;

    Entry entry;
    entry.level = request.getLevel();
    entry.overflow = request.getOverflow() or length < text.size();
    findSource(request.sender, entry.source);
    entry.message.assign(text.data(), length);
    entries.push(entry);

    message.output.status = 0;
}

bool LogPort::tryFlush()
{
    while(not entries.empty())
    {
        auto& entry = entries.front();

        if(not terminal.tryLog(entry.level, etl::string_view(entry.source.c_str(), entry.source.size()),
            etl::string_view(entry.message.c_str(), entry.message.size()), entry.overflow))
        {
            return false;
        }

        entries.pop();
    }

    return true;
}

void LogPort::flush()
{
    while(not entries.empty())
    {
        auto& entry = entries.front();

        terminal.log(entry.level, etl::string_view(entry.source.c_str(), entry.source.size()),
            etl::string_view(entry.message.c_str(), entry.message.size()), entry.overflow);
        entries.pop();
    }
}

void LogPort::findSource(kernel::ipc::PortId sender, Source& source)
{
    if(sys::lookup::api::findName(sender, source) == sys::lookup::msg::SUCCESS)
        return;

    auto port = utils::text::printPort(sender);
    source.assign(port.c_str(), port.size());
}
