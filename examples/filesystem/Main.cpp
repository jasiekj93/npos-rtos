/**
 * @file Main.cpp
 * @author Adrian Szczepanski
 * @date 2026-12-10
 */

#include <cstdio>

#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/kernel/ipc/SystemBus.hpp>

#include <libnpos/sys/lookup/Lookup.hpp>

#include <libnpos/littlefs/Port.hpp>

#include <libnpos/driver/emulator/ICache.hpp>
#include <libnpos/driver/emulator/Flash.hpp>

#include "UserApplication.hpp"


class FakeTickSource : public npos::kernel::TickSource
{
public:
    npos::kernel::Tick getTick() override { current++; return current - 1; }

    static npos::kernel::Tick now() { return current; }

    inline static npos::kernel::Tick current = 0;
};

int main()
{
    FakeTickSource fakeTickSource;
    npos::driver::emulator::Flash flash;
    npos::driver::emulator::ICache cache;

    npos::kernel::nps::SchedulerStatic<3> scheduler(fakeTickSource);
    npos::kernel::ipc::SystemBusStatic<3> systemBus;

    npos::sys::lookup::LookupStatic<1024, 10, 10> lookup;
    npos::littlefs::PortStatic<1024, 10, 10, 10> filesystem("fs", flash, &cache, "/", 5);
    UserApplication client;

    scheduler.add(lookup);
    systemBus.add(lookup);
    scheduler.add(filesystem);
    systemBus.add(filesystem);

    scheduler.add(client);
    systemBus.add(client);

    scheduler.run();
}