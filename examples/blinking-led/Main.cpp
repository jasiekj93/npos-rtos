/**
 * @file Main.cpp
 * @author Adrian Szczepanski
 * @date 2026-12-10
 */

#include <cstdio>

#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/kernel/ipc/SystemBus.hpp>

#include <libnpos/sys/lookup/Lookup.hpp>

#include <libnpos/driver/Port.hpp>
#include <libnpos/driver/handler/LedHandler.hpp>

#include <libnpos/driver/emulator/Led.hpp>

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
    npos::driver::emulator::Led led0;
    etl::vector<npos::driver::hal::Led*, 1> leds { &led0 };

    npos::kernel::nps::SchedulerStatic<3> scheduler(fakeTickSource);
    npos::kernel::ipc::SystemBusStatic<3> systemBus;

    npos::sys::lookup::LookupStatic<1024, 10, 10> lookup;
    npos::driver::PortStatic<1024, 10, 10> drivers("drivers", 10);
    UserApplication client("/dev/led");

    scheduler.add(lookup);
    systemBus.add(lookup);
    scheduler.add(drivers);
    systemBus.add(drivers);

    npos::driver::handler::LedHandler ledHandler("/dev/led", leds);
    drivers.add(ledHandler);

    scheduler.add(client);
    systemBus.add(client);

    scheduler.run();
}