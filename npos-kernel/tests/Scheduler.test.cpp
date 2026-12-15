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

TEST(Scheduler, DoesNotRunAFiberAfterItOverflowedItsStack)
{
    alignas(16) uint32_t stack[256];
    Fiber broken("broken", etl::span<uint32_t>(stack), overflowingEntry, stack, 5);
    TestFiber lowFiber("low", markEntry, &low, 1);

    scheduler.add(broken);
    scheduler.add(lowFiber);
    scheduler.run();

    CHECK(broken.isStackOverflowed());
    CHECK(traceIs("L"));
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
