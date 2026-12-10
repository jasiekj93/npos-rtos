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
    Tick getTick() override { return 0; }
};

struct Job
{
    int steps;
};

static void worker(void* arg)
{
    auto& job = *static_cast<Job*>(arg);
    const Fiber* self = Scheduler::getCurrentFiber();

    for(int i = 1; i <= job.steps; ++i)
    {
        std::printf("%-3s (priorytet %d): krok %d/%d\n", self->getName().data(), self->getPriority(), i, job.steps);
        Scheduler::yield();
    }

    std::printf("%-3s: koniec\n", self->getName().data());
}

alignas(16) static uint32_t stackH[1024];
alignas(16) static uint32_t stackM1[1024];
alignas(16) static uint32_t stackM2[1024];
alignas(16) static uint32_t stackL[1024];

int main()
{
    Job jobH{3}, jobM1{3}, jobM2{3}, jobL{2};

    // Kolejność dodawania celowo jest odwrotna do priorytetów: o wyniku decyduje priorytet, nie kolejność.
    Fiber l("L", { stackL, 1024 }, worker, &jobL, 0);
    Fiber m1("M1", { stackM1, 1024 }, worker, &jobM1, 1);
    Fiber m2("M2", { stackM2, 1024 }, worker, &jobM2, 1);
    Fiber h("H", { stackH, 1024 }, worker, &jobH, 2);

	FakeTickSource fakeTickSource;
    SchedulerStatic<4> scheduler(fakeTickSource);
    scheduler.add(l);
    scheduler.add(m1);
    scheduler.add(m2);
    scheduler.add(h);

    scheduler.run();

    std::printf("wszystkie fibery zakończone\n");
}