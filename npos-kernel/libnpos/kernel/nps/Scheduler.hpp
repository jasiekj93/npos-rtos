#pragma once

/**
 * @file Scheduler.hpp
 * @author Adrian Szczepanski
 * @date 07-12-2026
 */

#include <etl/vector.h>

#include <libnpos/kernel/Tick.hpp>
#include <libnpos/kernel/nps/Fiber.hpp>

namespace npos::kernel::nps
{
    class Scheduler
    {
    public:
        using FiberStorageInt = etl::ivector<Fiber*>;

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

        /**
         * @brief Yields execution from the current fiber back to the scheduler.
         * 
         */
        static void yield();

        static void sleep(Tick ticks);

        static void waitForEvent(volatile bool& eventFlag);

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
