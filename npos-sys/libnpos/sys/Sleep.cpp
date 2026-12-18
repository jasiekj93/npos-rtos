#include "Sleep.hpp"

#include <libnpos/kernel/nps/Scheduler.hpp>

namespace npos::sys
{
    void sleep(kernel::Tick ticks)
    {
        kernel::nps::Scheduler::sleep(ticks);
    }

    kernel::Tick getTick()
    {
        return kernel::nps::Scheduler::getTick();
    }
}