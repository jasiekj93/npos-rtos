/**
 * @file PsPorts.cpp
 * @author Adrian Szczepanski
 * @date 16-12-2026
 */

#ifdef NPOS_KERNEL_STATS

#include "PsPorts.hpp"

#include <etl/string.h>

#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/console/utils/Text.hpp>

using namespace npos;
using namespace npos::console::program;
using kernel::ipc::Port;
using kernel::nps::Fiber;

namespace
{
    constexpr size_t NAME_WIDTH = 12;
    constexpr size_t STATE_WIDTH = 18;
    constexpr size_t QUEUE_WIDTH = 21;
    constexpr size_t BYTES_PER_WORD = sizeof(uint32_t);

    etl::string_view stateName(const Fiber& fiber)
    {
        if(fiber.isFinished())
            return "FINISHED";

        switch(fiber.getState())
        {
        case Fiber::State::READY: return "READY";
        case Fiber::State::SLEEPING: return "SLEEPING";
        case Fiber::State::BLOCKED: return "BLOCKED";
        case Fiber::State::WAITING_FOR_EVENT: return "WAITING_FOR_EVENT";
        }

        return "?";
    }

    // Pads with spaces to `width`, but always leaves one space after a text that is longer.
    void appendColumn(etl::istring& out, etl::string_view text, size_t width)
    {
        out.append(text.data(), text.size());

        size_t padding = text.size() < width ? width - text.size() : 1;
        out.append(padding, ' ');
    }

    // Share of `ticks` in `total` with one decimal place, e.g. "12.5".
    void appendPercent(etl::istring& out, uint32_t ticks, uint32_t total)
    {
        uint32_t permille = total == 0 ? 0 : static_cast<uint32_t>(static_cast<uint64_t>(ticks) * 1000 / total);

        console::utils::text::appendNumber(out, permille / 10, 3);
        out.push_back('.');
        console::utils::text::appendNumber(out, permille % 10);
    }
}

PsPorts::PsPorts()
    : Program("psp", "psp - show the ports of the system bus, their state, CPU usage and stack usage")
{
}

int PsPorts::start(etl::string_view args)
{
    if(not host)
        return 1;

    auto* ports = kernel::ipc::SystemBus::getPorts();
    auto* scheduler = kernel::nps::Scheduler::getActive();

    if(not ports or not scheduler)
        return 1;

    if(not utils::text::trim(args).empty())
        return usage("psp");

    const auto upTime = scheduler->upTime();

    host->print("ID  NAME        PRI STATE              CPU%  CALLS  QUEUE(now/peak/max)  STACK(used/size B)\r\n");

    for(const Port* port : *ports)
    {
        etl::string<112> line;

        utils::text::appendNumber(line, port->getId(), 2);
        line.append("  ");
        appendColumn(line, port->getName(), NAME_WIDTH);
        utils::text::appendNumber(line, port->getPriority(), 3);
        line.push_back(' ');
        appendColumn(line, stateName(*port), STATE_WIDTH);
        appendPercent(line, port->getRunTicks(), upTime);
        line.push_back(' ');
        utils::text::appendNumber(line, port->getCalled(), 6);
        line.append("  ");
        etl::string<16> queue;
        utils::text::appendNumber(queue, port->getQueueSize());
        queue.push_back('/');
        utils::text::appendNumber(queue, port->getQueuePeak());
        queue.push_back('/');
        utils::text::appendNumber(queue, port->getQueueCapacity());
        appendColumn(line, etl::string_view(queue.c_str(), queue.size()), QUEUE_WIDTH);
        utils::text::appendNumber(line, port->getStackUsed() * BYTES_PER_WORD);
        line.push_back('/');
        utils::text::appendNumber(line, port->getStackSize() * BYTES_PER_WORD);

        if(port->isStackOverflowed())
            line.append(" OVF");

        line.append("\r\n");
        host->print(etl::string_view(line.c_str(), line.size()));
    }

    etl::string<64> summary;

    appendColumn(summary, "idle", 4 + NAME_WIDTH + 4 + STATE_WIDTH);
    appendPercent(summary, scheduler->getIdleTicks(), upTime);
    summary.append("\r\nup: ");
    utils::text::appendNumber(summary, upTime/1000);
    summary.append(" s\r\n");
    host->print(etl::string_view(summary.c_str(), summary.size()));

    return 0;
}

#endif
