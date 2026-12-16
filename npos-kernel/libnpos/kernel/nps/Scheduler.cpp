#include "Scheduler.hpp"

#include <libnpos/kernel/nps/Ctx.hpp>

using namespace npos::kernel;
using namespace npos::kernel::nps;

Scheduler::Scheduler(FiberStorageInt& fibers, TickSource& tickSource)
    : fibers(fibers)
    , tickSource(tickSource)
    , current(nullptr)
    , stackPointer(nullptr)
    , idleFunction()
    , watchdogFunction()
    , faultCallback()
{
}

bool Scheduler::add(Fiber& fiber)
{
    if(fibers.full())
        return false;
        
    fiber.stackPointer = NPOS_ctxInit(fiber.stack.data(), fiber.stack.size(), &Scheduler::trampoline);
    fibers.push_back(&fiber);

    return true;
}

void Scheduler::run()
{
    if(fibers.empty())
        return;

    active = this;
    stopRequested = false;
    etl::sort(fibers.begin(), fibers.end(), CompareFibers{});

#ifdef NPOS_KERNEL_STATS
    beginTick = tickSource.getTick();
#endif

    while(not stopRequested and not areAllFibersFinished())
    {
        if(watchdogFunction.is_valid())
            watchdogFunction();

        if(Fiber* fiber = pickReadyFiber(); fiber != nullptr)
        {
            current = fiber;
#ifdef NPOS_KERNEL_STATS
            auto startTick = tickSource.getTick();
#endif
            NPOS_ctxSwitch(&stackPointer, fiber->stackPointer);   // wracamy tu, gdy fiber zrobi yield/sleep/wait lub się skończy
#ifdef NPOS_KERNEL_STATS
            current->called++;
            current->runTicks += tickSource.getTick() - startTick;
#endif
            current = nullptr;
            inspectFiberStack(*fiber);
        }
        else if(idleFunction.is_valid())
        {
#ifdef NPOS_KERNEL_STATS
            auto startTick = tickSource.getTick();
#endif
            idleFunction();
#ifdef NPOS_KERNEL_STATS
            idleTicks += tickSource.getTick() - startTick;
#endif
        }
    }

    active = nullptr;
}

bool Scheduler::areAllFibersFinished() const
{
    for(const auto* fiber : fibers)
    {
        if(not fiber->finished)
            return false;
    }

    return true;
}

Fiber* Scheduler::pickReadyFiber()
{
    for(auto& fiber : fibers)
    {
        if(fiber->finished)
            continue;

        if(fiber->state == Fiber::State::SLEEPING and isWakeupFiberReached(*fiber))
            fiber->state = Fiber::State::READY;

        if(fiber->state == Fiber::State::WAITING_FOR_EVENT 
            and fiber->eventFlag != nullptr 
            and *fiber->eventFlag == true)
        {
            fiber->state = Fiber::State::READY;
            fiber->eventFlag = nullptr;
        }

        if(fiber->state == Fiber::State::READY)
            return fiber;
    }

    return nullptr;
}

void Scheduler::inspectFiberStack(Fiber& fiber)
{
    if(fiber.isStackOverflowed())
    {
        fiber.finished = true;     // uszkodzonego fibera nie wolno już uruchamiać

        if(faultCallback.is_valid())
            faultCallback(fiber, Fault::STACK_OVERFLOW);

        stopRequested = true;
    }
}

bool Scheduler::isWakeupFiberReached(Fiber& fiber)
{
    return static_cast<int32_t>(tickSource.getTick() - fiber.wakeupTime) >= 0;
}

void Scheduler::trampoline()
{
    Fiber* self = active->current;
    self->entry(self->argument);
    self->finished = true;

    for(;;)
        NPOS_ctxSwitch(&self->stackPointer, active->stackPointer);   // nikt już tu nie wróci
}

void Scheduler::yield()
{
    Fiber* self = active->current;
    NPOS_ctxSwitch(&self->stackPointer, active->stackPointer);
}

void Scheduler::stop()
{
    active->stopRequested = true;
    yield();
}

void Scheduler::sleep(Tick ticks)
{
    Fiber* self = active->current;
    self->wakeupTime = active->tickSource.getTick() + ticks;
    self->state = Fiber::State::SLEEPING;
    yield();
}

void Scheduler::waitForEvent(volatile bool& eventFlag) 
{
    Fiber* self = active->current;
    self->state = Fiber::State::WAITING_FOR_EVENT;
    self->eventFlag = &eventFlag;
    yield();
}
