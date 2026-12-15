#pragma once

/**
 * @file Mutex.hpp
 * @author Adrian Szczepanski
 * @date 15-12-2026
 */

#include <libnpos/kernel/nps/Scheduler.hpp>

namespace npos::sys
{
    /**
     * @brief A recursive mutex for the cooperative scheduler. Fibers give the control away only in calls (yield, sleep,
     * send...), so a flag is enough. The fiber that owns the mutex can take it again, it is free after the same number
     * of unlock() calls. tryLock() does not block. lock() waits in the scheduler (waitForEvent on the flag of the
     * mutex) until the mutex is free, so it can wait only in a fiber. Outside of the scheduler every caller is
     * the same "fiber", so nothing waits there.
     */
    class Mutex
    {
    public:
        inline bool tryLock()
        {
            auto* self = kernel::nps::Scheduler::getCurrentFiber();

            if(free)
            {
                free = false;
                owner = self;
                depth = 1;
                return true;
            }

            if(owner != self)
                return false;

            depth++;
            return true;
        }

        inline void lock()
        {
            // A fiber that was woken up can find the mutex taken again by another one, so it checks again.
            while(not tryLock())
                kernel::nps::Scheduler::waitForEvent(free);
        }

        // Has to be called by the owner, once for every successful lock() or tryLock().
        inline void unlock()
        {
            if(free)
                return;

            if(--depth == 0)
            {
                owner = nullptr;
                free = true;
            }
        }

        inline bool isLocked() const { return not free; }

    private:
        volatile bool free = true;
        const kernel::nps::Fiber* owner = nullptr;
        unsigned depth = 0;
    };

    // Takes the mutex and releases it at the end of the scope. TRY does not wait, so check owns() before using
    // the resource. WAIT waits for the mutex (see Mutex::lock()) and always owns it.
    class Lock
    {
    public:
        enum Mode { TRY, WAIT };

        explicit Lock(Mutex& mutex, Mode mode = TRY) : mutex(mutex)
        {
            if(mode == WAIT)
            {
                mutex.lock();
                owned = true;
            }
            else
                owned = mutex.tryLock();
        }

        ~Lock() { if(owned) mutex.unlock(); }

        Lock(const Lock&) = delete;
        Lock& operator=(const Lock&) = delete;

        inline bool owns() const { return owned; }

    private:
        Mutex& mutex;
        bool owned = false;
    };
}
