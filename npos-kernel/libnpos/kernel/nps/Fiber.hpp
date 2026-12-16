#pragma once

/**
 * @file Fiber.hpp
 * @author Adrian Szczepanski
 * @date 07-12-2026
 */

#include <etl/string_view.h>
#include <etl/span.h>

#include <libnpos/kernel/Tick.hpp>

namespace npos::kernel::nps
{
    class Fiber
    {
    public:
        enum class State
        {
            READY,
            SLEEPING,
            BLOCKED,
            WAITING_FOR_EVENT
        };

        using Entry = void (*)(void* arg);
        using Priority = uint8_t;

        Fiber(etl::string_view name, etl::span<uint32_t> stack, Entry entry, void* arg, Priority priority = 0);

        inline auto getName() const { return name; }
        inline auto getPriority() const { return priority; }
        inline auto getState() const { return state; }
        inline bool isFinished() const { return finished; }
#ifdef NPOS_KERNEL_STATS
        inline auto getRunTicks() const { return runTicks; }
        inline auto getCalled() const { return called; }
#endif
        
        size_t getStackSize() const; 
        size_t getStackUsed() const;
        inline auto getStackFree() const { return getStackSize() - getStackUsed(); }
        bool isStackOverflowed() const;

    protected:
        static constexpr uint32_t STACK_FILL = 0xDEADBEEF;
        static constexpr uint32_t STACK_GUARD = 0xFEEDFACE;
        static constexpr size_t GUARD_WORDS = 4;
        static constexpr size_t MIN_STACK_WORDS = 64;

        friend class Scheduler;



        State state = State::READY;

        etl::string_view name;
        etl::span<uint32_t> stack;
        Entry entry;
        void* argument;
        Priority priority;
        void* stackPointer = nullptr;        // zapisany sp, gdy fiber nie działa (tu leży jego "zakładka")
        bool finished = false;
        Tick wakeupTime = 0;
        volatile bool* eventFlag = nullptr;
        Tick runTicks = 0;
        unsigned called = 0;
    };

    template <size_t SIZE>
    class FiberStatic : public Fiber
    {
    public:
        FiberStatic(etl::string_view name, Entry entry, void* arg, Priority priority = 0)
            : Fiber(name, stack, entry, arg, priority) {}

    private:
        alignas(16) uint32_t stack[SIZE];
    };

    struct CompareFibers : public etl::binary_function<Fiber, Fiber, bool>
    {
        bool operator()(const Fiber* lhs, const Fiber* rhs) const
        {
            return lhs->getPriority() > rhs->getPriority();
        }
    };
}