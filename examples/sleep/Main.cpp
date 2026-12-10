/**
 * @file Main.cpp
 * @author Adrian Szczepanski
 * @date 2026-12-10
 */

#include <cstdio>

#include <libnpos/kernel/nps/Scheduler.hpp>

using namespace npos::kernel;
using namespace npos::kernel::nps;

class FakeTickSource : public TickSource
{
public:
    Tick getTick() override { current++; return current - 1; }

    static Tick now() { return current; }

    inline static Tick current = 0;
};

static void periodic(void* arg)
{
    auto period = *static_cast<Tick*>(arg);
    const Fiber* self = Scheduler::getCurrentFiber();

    for(int i = 1; i <= 3; ++i)
    {
        std::printf("[t=%2u] %-2s: praca %d/3, śpię %u ticków (czyli do %u)\n",
            static_cast<unsigned>(FakeTickSource::now()), 
            self->getName().data(), 
            i, 
            static_cast<unsigned>(period),
            static_cast<unsigned>(FakeTickSource::now() + period));

        Scheduler::sleep(period);
    }

    std::printf("[t=%2u] %-2s: koniec\n", static_cast<unsigned>(FakeTickSource::now()), self->getName().data());
}

static void background(void*)
{
    const Fiber* self = Scheduler::getCurrentFiber();

    for(int i = 1; i <= 12; ++i)
    {
        std::printf("[t=%2u] %-2s: pracuję %d/12\n", static_cast<unsigned>(FakeTickSource::now()), self->getName().data(), i);
        Scheduler::yield();     // zawsze gotowy: oddaje sterowanie, ale nie śpi
    }

    std::printf("[t=%2u] %-2s: koniec\n", static_cast<unsigned>(FakeTickSource::now()), self->getName().data());
}

int main()
{
    Tick periodH = 6, periodM = 10;

    FiberStatic<1024> h("H", periodic, &periodH, 2);
    FiberStatic<1024> m("M", periodic, &periodM, 1);
    FiberStatic<1024> l("L", background, nullptr, 0);

    FakeTickSource fakeTickSource;
    SchedulerStatic<3> scheduler(fakeTickSource);
    scheduler.add(l);
    scheduler.add(m);
    scheduler.add(h);

    scheduler.run();

    std::printf("wszystkie fibery zakończone\n");
}