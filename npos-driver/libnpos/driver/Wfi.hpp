#pragma once

/**
 * @file Wfi.hpp
 * @author Adrian Szczepanski
 * @date 11-12-2026
 */

#include <etl/optional.h>

#include <libnpos/driver/Interrupt.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>

namespace npos::driver
{
    template<typename Start>
    etl::optional<Interrupt> waitForInterrupt(Interruptable& interruptable, Start&& start, Channel channel = 0)
    {
        Interrupt result;
        interruptable.setInterruptHandler(&result, channel);

        if(not start())
        {
            interruptable.clearInterruptHandler(channel);
            return etl::nullopt;
        }

        kernel::nps::Scheduler::waitForEvent(result.handled);
        interruptable.clearInterruptHandler(channel);

        return result;
    }
}