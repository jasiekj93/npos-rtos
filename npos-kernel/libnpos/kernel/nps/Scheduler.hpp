#pragma once

/**
 * @file Scheduler.hpp
 * @author Adrian Szczepanski
 * @date 07-12-2026
 */

#include <etl/vector.h>
#include <etl/delegate.h>

#include <libnpos/kernel/Tick.hpp>
#include <libnpos/kernel/nps/Fiber.hpp>

namespace npos::kernel::nps
{
    class Scheduler
    {
    public:
        enum class Fault
        {
            STACK_OVERFLOW,
        };

        using FiberStorageInt = etl::ivector<Fiber*>;
        using IdleFunction = etl::delegate<void()>;
        using WatchdogFunction = etl::delegate<void()>;
        using FaultCallback = etl::delegate<void(const Fiber&, Fault)>;

        template<size_t N>
        using FiberStorage = etl::vector<Fiber*, N>;

        Scheduler(FiberStorageInt&, TickSource&);

        bool add(Fiber& fiber);        

        /**
         * @brief Runs the fibers. Returns when all of them are finished (also those stopped because of a stack overflow).
         * Without fibers it returns at once. Fibers that wait for something that never comes keep it running.
         */
        void run();

        /**
         * @brief Makes run() return after the fiber that called it gives control back (the fibers stay as they are).
         * For tests and for shutting a system down, a fiber that never ends would otherwise keep run() forever.
         */
        static void stop();

        inline static auto* getCurrentFiber() { return active ? active->current : nullptr; }
        inline static auto* getActive() { return active; }

        /**
         * @brief Set the Idle Function object
         * @note Function is called on scheduler stack (main stack), so it is prohibited to call yield, sleep, or waitForEvent from within it.
         * @param idle  The idle function to set.
         */
        inline void setIdleFunction(IdleFunction idle) { idleFunction = idle; }

        /**
         * @brief Set the Watchdog Function object
         * @note Function is called on scheduler stack (main stack), so it is prohibited to call yield, sleep, or waitForEvent from within it.
         * @param watchdog  The watchdog function to set.
         */
        inline void setWatchdogFunction(WatchdogFunction watchdog) { watchdogFunction = watchdog; }

        /**
         * @brief Set the Fault Callback object
         * @note Function is called on scheduler stack (main stack), so it is prohibited to call yield, sleep, or waitForEvent from within it.
         * @param fault  The fault callback function to set.
         */
        inline void setFaultCallback(FaultCallback fault) { faultCallback = fault; }


#ifdef NPOS_KERNEL_STATS
        inline auto getIdleTicks() const { return idleTicks; }
        inline auto upTime() const { return tickSource.getTick() - beginTick; }
        inline auto& getFibers() const { return fibers; }
#endif

        /**
         * @brief Yields execution from the current fiber back to the scheduler.
         * 
         */
        static void yield();

        /**
         * @brief Puts the current fiber to sleep for the specified number of ticks.
         * 
         * @param ticks  Number of ticks to sleep.
         */
        static void sleep(Tick ticks);

        /**
         * @brief Puts the current fiber to wait for the specified event flag to become true.
         * 
         * @param eventFlag  The event flag to wait for.
         */
        static void waitForEvent(volatile bool& eventFlag);

        /**
         * @brief Get the current tick count from the tick source.
         * 
         * @return Tick 
         */
        static inline Tick getTick() { return active->tickSource.getTick(); }

    protected:
        /**
         * @brief Trampoline function for fibers. This is the first function executed by each fiber.
         * It does not return to any caller and ends by switching back to the scheduler.
         * 
         */
        static void trampoline();


        // /**
        //  * @brief Calls sleep for the current fiber for the specified number of ticks.
        //  * 
        //  * @param ticks  Number of ticks to sleep.
        //  */
        // static void sleep(Tick ticks);

        Fiber* pickReadyFiber();
        bool areAllFibersFinished() const;
        void inspectFiberStack(Fiber&);
        bool isWakeupFiberReached(Fiber&);
        
    private:
        static inline Scheduler* active = nullptr;    

        FiberStorageInt& fibers;
        TickSource& tickSource;
        Fiber* current = nullptr;
        void* stackPointer = nullptr;
        bool stopRequested = false;
        IdleFunction idleFunction;
        WatchdogFunction watchdogFunction;
        FaultCallback faultCallback;
#ifdef NPOS_KERNEL_STATS
        Tick idleTicks = 0;
        Tick beginTick = 0;
#endif
    };

    template<size_t N>
    class SchedulerStatic : public Scheduler
    {
    public:
        SchedulerStatic(TickSource& tickSource)
            : Scheduler(fibersStatic, tickSource) 
        {}

    private:
        FiberStorage<N> fibersStatic;
    };
}
