#pragma once

#include <type_traits>

#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/sys/lookup/Lookup.hpp>
#include <libnpos/driver/Port.hpp>

namespace rig
{
    class FakeTickSource : public npos::kernel::TickSource
    {
    public:
        // The time passes slowly, so a port that polls (sleeps a tick in a loop) does not starve the lower ones.
        npos::kernel::Tick getTick() override { return calls++ / CALLS_PER_TICK; }

    private:
        static constexpr npos::kernel::Tick CALLS_PER_TICK = 16;

        npos::kernel::Tick calls = 0;
    };

    /**
     * @brief A Lookup, the driver port of the test (add the handlers to `drivers` before run()), a port that runs the
     * function of the test and, if given, a fiber that plays the interrupts (it runs when everything else waits).
     * Fibers can't use CHECKs, so the functions write what they learn to variables and the test checks them after run().
     */
    class Rig
    {
    public:
        // Ids of the ports: lookup 0, drivers 1, runner 2, watchdog 3, extra 4.
        static constexpr npos::kernel::ipc::PortId DRIVERS = 1;

        Rig()
        {
            npos::sys::lookup::api::lookupPort = npos::kernel::ipc::NULL_PORT;
        }

        template<typename Body>
        void run(Body&& body)
        {
            runWithInterrupts(body, []{});
        }

        template<typename Body, typename Interrupts>
        void runWithInterrupts(Body&& body, Interrupts&& interrupts)
        {
            using BodyType = std::remove_reference_t<Body>;
            using InterruptsType = std::remove_reference_t<Interrupts>;

            Runner runner(&Rig::invoke<BodyType>, &body);
            Watchdog watchdog;
            npos::kernel::nps::FiberStatic<1024> isr("isr", &Rig::invokeIsr<InterruptsType>, &interrupts, 0);

            npos::kernel::ipc::SystemBusStatic<5> bus;
            bus.add(lookup);
            bus.add(drivers);
            bus.add(runner);
            bus.add(watchdog);

            if(extra != nullptr)
                bus.add(*extra);

            bus.makeActive();

            npos::kernel::nps::SchedulerStatic<6> scheduler(tickSource);
            scheduler.add(lookup);
            scheduler.add(drivers);
            scheduler.add(runner);
            scheduler.add(watchdog);
            scheduler.add(isr);

            if(extra != nullptr)
                scheduler.add(*extra);

            scheduler.run();

            finished = runner.finished;
        }

        // The function ended, the watchdog did not have to stop a hang.
        bool finished = false;

        npos::driver::PortStatic<2048, 4, 6> drivers{"drivers", 5};

        // A port that is not a handler (e.g. UartIntBuffered), it gets the id 4.
        npos::kernel::ipc::Port* extra = nullptr;

    private:
        template<typename Callable>
        static void invoke(void* context)
        {
            (*static_cast<Callable*>(context))();
        }

        template<typename Callable>
        static void invokeIsr(void* context)
        {
            // The interrupts come when the rest of the system has nothing to do (it waits for them).
            (*static_cast<Callable*>(context))();
        }

        class Runner : public npos::kernel::ipc::PortStatic<4096, 2>
        {
        public:
            Runner(void (*body)(void*), void* context)
                : PortStatic("runner", 1), body(body), context(context)
            {
            }

            void process() override
            {
                body(context);
                finished = true;
                npos::kernel::nps::Scheduler::stop();
            }

            bool finished = false;

        private:
            void (*body)(void*);
            void* context;
        };

        class Watchdog : public npos::kernel::ipc::PortStatic<512, 2>
        {
        public:
            Watchdog() : PortStatic("watchdog", 30) {}

            void process() override
            {
                npos::kernel::nps::Scheduler::sleep(50000);
                npos::kernel::nps::Scheduler::stop();
            }
        };

        FakeTickSource tickSource;
        npos::sys::lookup::LookupStatic<512, 8, 8> lookup{10};
    };
}
