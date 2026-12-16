#include <libnpos/kernel/nps/Scheduler.hpp>

#include "Support.hpp"

#include <CppUTest/TestHarness.h>

using namespace npos::kernel;
using namespace npos::kernel::nps;
using namespace npos::kernel::test;

namespace
{
    using TestFiber = FiberStatic<1024>;

    volatile bool flag = false;
    Tick sleepStart = 0;
    Tick sleepEnd = 0;
    CountingTickSource* tickInUse = nullptr;
    const Fiber* seenFiber = nullptr;

    void markEntry(void* arg)
    {
        mark(*static_cast<const char*>(arg));
    }

    void yieldingEntry(void* arg)
    {
        for(int i = 0; i < 3; ++i)
        {
            mark(*static_cast<const char*>(arg));
            Scheduler::yield();
        }
    }

    void sleepingEntry(void*)
    {
        mark('a');
        sleepStart = tickInUse->now;
        Scheduler::sleep(10);
        sleepEnd = tickInUse->now;
        mark('b');
    }

    void waitingEntry(void*)
    {
        mark('w');
        Scheduler::waitForEvent(flag);
        mark('e');
    }

    void settingEntry(void*)
    {
        mark('s');
        flag = true;
        Scheduler::yield();
        mark('t');
    }

    void stoppingEntry(void*)
    {
        mark('a');
        Scheduler::stop();
        mark('!');
    }

    void currentFiberEntry(void*)
    {
        seenFiber = Scheduler::getCurrentFiber();
    }

    void overflowingEntry(void* arg)
    {
        // The guard words are at the bottom of the stack.
        static_cast<uint32_t*>(arg)[0] = 0;
        Scheduler::yield();
        mark('!');
    }

    unsigned idleCalls = 0;
    unsigned watchdogCalls = 0;
    unsigned faultCalls = 0;
    const Fiber* faultFiber = nullptr;
    Scheduler::Fault faultKind = static_cast<Scheduler::Fault>(-1);
    bool idleSawNoFiber = false;

    void idle() { ++idleCalls; idleSawNoFiber = (Scheduler::getCurrentFiber() == nullptr); }
    void watchdog() { ++watchdogCalls; }

    void fault(const Fiber& fiber, Scheduler::Fault kind)
    {
        ++faultCalls;
        faultFiber = &fiber;
        faultKind = kind;
    }

    void deepEntry(void*)
    {
        volatile uint8_t buffer[512];

        for(size_t i = 0; i < sizeof(buffer); ++i)
            buffer[i] = static_cast<uint8_t>(i);

        mark('d');
    }
}

TEST_GROUP(Scheduler)
{
    CountingTickSource tick;
    SchedulerStatic<4> scheduler{tick};

    char a = 'a', b = 'b', c = 'c';
    char high = 'H', middle = 'M', low = 'L';

    void setup() override
    {
        trace().clear();
        flag = false;
        sleepStart = sleepEnd = 0;
        seenFiber = nullptr;
        tickInUse = &tick;
        idleCalls = watchdogCalls = faultCalls = 0;
        faultFiber = nullptr;
        idleSawNoFiber = false;
    }
};

TEST(Scheduler, ReturnsAtOnceWithoutFibers)
{
    scheduler.run();

    CHECK(traceIs(""));
}

TEST(Scheduler, RunsEveryFiberToTheEnd)
{
    TestFiber first("a", markEntry, &a), second("b", markEntry, &b), third("c", markEntry, &c);

    CHECK(scheduler.add(first));
    CHECK(scheduler.add(second));
    CHECK(scheduler.add(third));
    scheduler.run();

    CHECK_EQUAL(3, trace().size());
}

TEST(Scheduler, RefusesFibersWhenTheStorageIsFull)
{
    SchedulerStatic<2> small(tick);
    TestFiber first("a", markEntry, &a), second("b", markEntry, &b), third("c", markEntry, &c);

    CHECK(small.add(first));
    CHECK(small.add(second));
    CHECK(not small.add(third));
}

TEST(Scheduler, RunsFibersByPriority)
{
    TestFiber lowFiber("low", markEntry, &low, 1), highFiber("high", markEntry, &high, 9), middleFiber("middle", markEntry, &middle, 5);

    scheduler.add(lowFiber);
    scheduler.add(highFiber);
    scheduler.add(middleFiber);
    scheduler.run();

    CHECK(traceIs("HML"));
}

TEST(Scheduler, YieldDoesNotLetALowerPriorityFiberRun)
{
    TestFiber lowFiber("low", markEntry, &low, 1), highFiber("high", yieldingEntry, &high, 9);

    scheduler.add(lowFiber);
    scheduler.add(highFiber);
    scheduler.run();

    CHECK(traceIs("HHHL"));
}

TEST(Scheduler, SleepLetsALowerPriorityFiberRunAndWakesUpAfterTheTicks)
{
    TestFiber sleeper("sleeper", sleepingEntry, nullptr, 5), lowFiber("low", markEntry, &low, 1);

    scheduler.add(sleeper);
    scheduler.add(lowFiber);
    scheduler.run();

    CHECK(traceIs("aLb"));
    CHECK(sleepEnd - sleepStart >= 10);
}

TEST(Scheduler, SleepWorksAcrossTheTickOverflow)
{
    TestFiber sleeper("sleeper", sleepingEntry, nullptr, 5);

    tick.now = 0xFFFFFFF8;
    scheduler.add(sleeper);
    scheduler.run();

    CHECK(traceIs("ab"));
    CHECK(sleepEnd - sleepStart >= 10);
}

TEST(Scheduler, WaitForEventResumesAfterTheFlagIsSet)
{
    TestFiber waiter("waiter", waitingEntry, nullptr, 5), setter("setter", settingEntry, nullptr, 1);

    scheduler.add(waiter);
    scheduler.add(setter);
    scheduler.run();

    CHECK(traceIs("wset"));
}

TEST(Scheduler, StopMakesRunReturnWhileFibersAreNotFinished)
{
    TestFiber stopper("stopper", stoppingEntry, nullptr, 5), lowFiber("low", markEntry, &low, 1);

    scheduler.add(stopper);
    scheduler.add(lowFiber);
    scheduler.run();

    CHECK(traceIs("a"));
}

TEST(Scheduler, TellsWhichFiberIsRunning)
{
    TestFiber fiber("fiber", currentFiberEntry, nullptr);

    POINTERS_EQUAL(nullptr, Scheduler::getCurrentFiber());

    scheduler.add(fiber);
    scheduler.run();

    POINTERS_EQUAL(&fiber, seenFiber);
    POINTERS_EQUAL(nullptr, Scheduler::getCurrentFiber());
}

TEST(Scheduler, AStackOverflowStopsTheScheduler)
{
    alignas(16) uint32_t stack[256];
    Fiber broken("broken", etl::span<uint32_t>(stack), overflowingEntry, stack, 5);
    TestFiber lowFiber("low", markEntry, &low, 1);

    scheduler.add(broken);
    scheduler.add(lowFiber);
    scheduler.run();

    CHECK(broken.isStackOverflowed());
    CHECK(traceIs(""));
}

TEST(Scheduler, TellsTheFaultCallbackWhichFiberOverflowedItsStack)
{
    alignas(16) uint32_t stack[256];
    Fiber broken("broken", etl::span<uint32_t>(stack), overflowingEntry, stack, 5);
    TestFiber fine("fine", markEntry, &low, 1);

    scheduler.setFaultCallback(Scheduler::FaultCallback::create<&fault>());
    scheduler.add(fine);
    scheduler.add(broken);
    scheduler.run();

    CHECK_EQUAL(1, faultCalls);
    POINTERS_EQUAL(&broken, faultFiber);
    CHECK(Scheduler::Fault::STACK_OVERFLOW == faultKind);
}

TEST(Scheduler, DoesNotCallTheFaultCallbackWhenNothingIsWrong)
{
    TestFiber fiber("fiber", yieldingEntry, &a);

    scheduler.setFaultCallback(Scheduler::FaultCallback::create<&fault>());
    scheduler.add(fiber);
    scheduler.run();

    CHECK_EQUAL(0, faultCalls);
}

TEST(Scheduler, CallsTheIdleFunctionWhenNoFiberIsReady)
{
    TestFiber sleeper("sleeper", sleepingEntry, nullptr, 5);

    scheduler.setIdleFunction(Scheduler::IdleFunction::create<&idle>());
    scheduler.add(sleeper);
    scheduler.run();

    CHECK(idleCalls > 0);
    CHECK(idleSawNoFiber);
    CHECK(traceIs("ab"));
}

TEST(Scheduler, DoesNotCallTheIdleFunctionWhileAFiberIsReady)
{
    TestFiber fiber("fiber", yieldingEntry, &a);

    scheduler.setIdleFunction(Scheduler::IdleFunction::create<&idle>());
    scheduler.add(fiber);
    scheduler.run();

    CHECK_EQUAL(0, idleCalls);
}

TEST(Scheduler, CallsTheWatchdogFunctionOnceForEveryTurnOfTheLoop)
{
    // Three yields and the end: the fiber is switched in four times.
    TestFiber fiber("fiber", yieldingEntry, &a);

    scheduler.setWatchdogFunction(Scheduler::WatchdogFunction::create<&watchdog>());
    scheduler.add(fiber);
    scheduler.run();

    CHECK_EQUAL(4, watchdogCalls);
}

TEST(Scheduler, CallsTheWatchdogFunctionAlsoWhenNothingIsReady)
{
    TestFiber sleeper("sleeper", sleepingEntry, nullptr, 5);

    scheduler.setWatchdogFunction(Scheduler::WatchdogFunction::create<&watchdog>());
    scheduler.setIdleFunction(Scheduler::IdleFunction::create<&idle>());
    scheduler.add(sleeper);
    scheduler.run();

    CHECK(idleCalls > 0);
    CHECK(watchdogCalls > idleCalls);
}

TEST(Scheduler, ShowsHowMuchStackAFiberUsed)
{
    TestFiber fiber("fiber", deepEntry, nullptr);

    CHECK_EQUAL(0, fiber.getStackUsed());

    scheduler.add(fiber);
    scheduler.run();

    CHECK(fiber.getStackUsed() >= 512 / sizeof(uint32_t));
    CHECK_EQUAL(fiber.getStackSize(), fiber.getStackUsed() + fiber.getStackFree());
    CHECK(not fiber.isStackOverflowed());
}
