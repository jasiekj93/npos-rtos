#pragma once

#include <etl/vector.h>

#include <libnpos/kernel/Tick.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/kernel/ipc/SystemBus.hpp>

namespace npos::kernel::test
{
    // Every read moves the time by one tick, so the loops of the scheduler that wait for a wake up always end.
    class CountingTickSource : public TickSource
    {
    public:
        Tick getTick() override { return now++; }

        Tick now = 0;
    };

    // Fibers can't use CHECKs, they leave their marks here and the test looks at them after run().
    using Trace = etl::vector<char, 64>;

    inline Trace& trace()
    {
        static Trace instance;
        return instance;
    }

    inline void mark(char c)
    {
        trace().push_back(c);
    }

    inline bool traceIs(const char* expected)
    {
        auto& marks = trace();
        size_t i = 0;

        for(; expected[i] != '\0'; ++i)
        {
            if(i >= marks.size() or marks[i] != expected[i])
                return false;
        }

        return i == marks.size();
    }
}
