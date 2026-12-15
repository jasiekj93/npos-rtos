#include <libnpos/sys/Mutex.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>
#include <etl/vector.h>

#include <CppUTest/TestHarness.h>

using namespace npos::sys;

TEST_GROUP(Mutex)
{
    Mutex mutex;
};

TEST(Mutex, CanBeTakenAgainAfterUnlock)
{
    mutex.tryLock();
    mutex.unlock();

    CHECK(not mutex.isLocked());
    CHECK(mutex.tryLock());
}

TEST(Mutex, TheOwnerCanTakeItAgainAndItIsFreeAfterTheSameNumberOfUnlocks)
{
    CHECK(mutex.tryLock());
    CHECK(mutex.tryLock());
    mutex.lock();

    mutex.unlock();
    mutex.unlock();
    CHECK(mutex.isLocked());

    mutex.unlock();
    CHECK(not mutex.isLocked());
}

TEST(Mutex, LockHoldsTheMutexUntilTheEndOfTheScope)
{
    {
        Lock lock(mutex);
        CHECK(lock.owns());
        CHECK(mutex.isLocked());
    }

    CHECK(not mutex.isLocked());
}

namespace
{
    using namespace npos::kernel;

    class CountingTickSource : public TickSource
    {
    public:
        Tick getTick() override { return now++; }

    private:
        Tick now = 0;
    };

    Mutex shared;
    etl::vector<char, 16> marks;

    void owner(void*)
    {
        shared.lock();
        marks.push_back('a');
        nps::Scheduler::sleep(20);
        marks.push_back('b');
        shared.unlock();
    }

    void recursiveOwner(void*)
    {
        shared.lock();
        shared.lock();
        shared.unlock();
        marks.push_back('a');
        nps::Scheduler::sleep(20);
        marks.push_back('b');
        shared.unlock();
    }

    // Starts after the owner took the mutex (it has a higher priority and sleeps inside), so it has to wait.
    void waiter(void* name)
    {
        Lock lock(shared, Lock::WAIT);
        marks.push_back(*static_cast<const char*>(name));
    }

    void tryer(void*)
    {
        Lock lock(shared);
        marks.push_back(lock.owns() ? 'T' : 'n');
    }
}

TEST_GROUP(MutexWait)
{
    CountingTickSource tick;
    nps::SchedulerStatic<4> scheduler{tick};
    char first = 'x', second = 'y';

    void setup() override
    {
        shared = Mutex();
        marks.clear();
    }

    bool marksAre(const char* expected)
    {
        etl::vector<char, 16> wanted;
        for(; *expected; ++expected)
            wanted.push_back(*expected);
        return wanted == marks;
    }
};

TEST(MutexWait, LockWaitsUntilTheOwnerUnlocks)
{
    nps::FiberStatic<1024> a("owner", owner, nullptr, 5), b("waiter", waiter, &first, 1);
    scheduler.add(a);
    scheduler.add(b);
    scheduler.run();

    CHECK(marksAre("abx"));
    CHECK(not shared.isLocked());
}

TEST(MutexWait, EveryWaiterGetsTheMutexInTurn)
{
    nps::FiberStatic<1024> a("owner", owner, nullptr, 5), b("w1", waiter, &first, 2), c("w2", waiter, &second, 1);
    scheduler.add(a);
    scheduler.add(b);
    scheduler.add(c);
    scheduler.run();

    CHECK(marksAre("abxy"));
    CHECK(not shared.isLocked());
}

TEST(MutexWait, AnotherFiberWaitsUntilTheOwnerUnlockedEveryLevel)
{
    nps::FiberStatic<1024> a("owner", recursiveOwner, nullptr, 5), b("waiter", waiter, &first, 1);
    scheduler.add(a);
    scheduler.add(b);
    scheduler.run();

    CHECK(marksAre("abx"));
    CHECK(not shared.isLocked());
}

TEST(MutexWait, TryLockDoesNotWaitForTheOwner)
{
    nps::FiberStatic<1024> a("owner", owner, nullptr, 5), b("tryer", tryer, nullptr, 1);
    scheduler.add(a);
    scheduler.add(b);
    scheduler.run();

    CHECK(marksAre("anb"));
    CHECK(not shared.isLocked());
}
