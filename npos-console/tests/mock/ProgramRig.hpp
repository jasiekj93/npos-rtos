#pragma once

/**
 * @file ProgramRig.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/sys/lookup/Lookup.hpp>
#include <libnpos/littlefs/Port.hpp>
#include <libnpos/driver/Port.hpp>
#include <libnpos/driver/handler/RtcClock.hpp>
#include <libnpos/driver/emulator/Rtc.hpp>
#include <libnpos/console/Program.hpp>

#include "FakeHost.hpp"
#include "RamFlash.hpp"

namespace mock
{
    class FakeTickSource : public npos::kernel::TickSource
    {
    public:
        npos::kernel::Tick getTick() override { return current++; }

    private:
        npos::kernel::Tick current = 0;
    };

    // One command line of a script and what came out of it.
    struct Step
    {
        npos::console::Program* program;
        const char* args;
    };

    struct Outcome
    {
        int code = -1;
        etl::string<2048> output;
    };

    /**
     * @brief Runs commands the way the terminal does, in the fiber of a port, with a filesystem ("/" on a RAM flash)
     * and a clock device ("/dev/rtc") that answer them. The commands of a script run one after another, so a
     * test can create a file with one and read it with another.
     */
    class ProgramRig
    {
    public:
        static constexpr size_t MAX_STEPS = 8;

        ProgramRig()
        {
            npos::sys::lookup::api::lookupPort = npos::kernel::ipc::NULL_PORT;
            drivers.add(clock);
        }

        template<size_t N>
        void run(Step (&steps)[N])
        {
            static_assert(N <= MAX_STEPS);
            Runner runner(host, steps, N, outcomes);

            npos::kernel::ipc::SystemBusStatic<4> bus;
            bus.add(lookup);
            bus.add(filesystem);
            bus.add(drivers);
            bus.add(runner);
            bus.makeActive();

            npos::kernel::nps::SchedulerStatic<4> scheduler(tickSource);
            scheduler.add(lookup);
            scheduler.add(filesystem);
            scheduler.add(drivers);
            scheduler.add(runner);
            scheduler.run();
        }

        FakeHost host;
        Outcome outcomes[MAX_STEPS];
        npos::driver::emulator::Rtc rtc;

    private:
        class Runner : public npos::kernel::ipc::PortStatic<4096, 2>
        {
        public:
            Runner(FakeHost& host, Step* steps, size_t count, Outcome* outcomes)
                : PortStatic("runner", 1), host(host), steps(steps), count(count), outcomes(outcomes)
            {
            }

            void process() override
            {
                for(size_t i = 0; i < count; i++)
                {
                    host.output.clear();
                    steps[i].program->setHost(&host);
                    outcomes[i].code = steps[i].program->start(steps[i].args);
                    outcomes[i].output = host.output;
                }

                npos::kernel::nps::Scheduler::stop();
            }

        private:
            FakeHost& host;
            Step* steps;
            size_t count;
            Outcome* outcomes;
        };

        FakeTickSource tickSource;
        RamFlash flash;
        npos::sys::lookup::LookupStatic<1024, 8, 8> lookup{10};
        npos::littlefs::PortStatic<4096, 4, 4, 4> filesystem{"fs", flash, nullptr, "/", 5};
        npos::driver::PortStatic<1024, 4, 2> drivers{"drivers", 5};
        npos::driver::handler::RtcClock clock{"/dev/rtc", rtc};
    };
}
