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
        void run();

        inline auto* getActive() { return active; }

    protected:
        /**
         * @brief Trampoline function for fibers. This is the first function executed by each fiber.
         * It does not return to any caller and ends by switching back to the scheduler.
         * 
         */
        static void trampoline();

        Fiber* pickReadyFiber();
        void inspectFiberStack(Fiber&);
        bool isWakeupFiberReached(Fiber&);
        
    private:
        static inline Scheduler* active = nullptr;    

        FiberStorageInt& fibers;
        TickSource& tickSource;
        Fiber* current = nullptr;
        void* stackPointer = nullptr;
    };
}
