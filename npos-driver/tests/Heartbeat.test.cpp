#include <libnpos/driver/Heartbeat.hpp>
#include <libnpos/driver/Port.hpp>
#include <libnpos/driver/handler/LedHandler.hpp>
#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/sys/lookup/Lookup.hpp>

#include "Fakes.hpp"
#include "Rig.hpp"

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::driver;

namespace
{
    // Ends the test after some time. It has the highest priority, so a heartbeat that never ends can't hang it.
    class Stopper : public kernel::ipc::PortStatic<512, 2>
    {
    public:
        Stopper() : PortStatic("stopper", 30) {}

        void process() override
        {
            kernel::nps::Scheduler::sleep(1000);
            kernel::nps::Scheduler::stop();
        }
    };
}

TEST_GROUP(Heartbeat)
{
    rig::FakeTickSource tick;
    fake::Led led;
    etl::vector<hal::Led*, 1> ledStorage;
    handler::LedHandler ledHandler{"/dev/led", ledStorage};

    void setup() override
    {
        sys::lookup::api::lookupPort = kernel::ipc::NULL_PORT;
        ledStorage.push_back(&led);
    }

    // Ports: lookup 0, drivers 1, heartbeat 2, stopper 3.
    void run(Heartbeat& heartbeat)
    {
        sys::lookup::LookupStatic<512, 8, 8> lookup(10);
        driver::PortStatic<1024, 4, 1> drivers("drivers", 5);
        Stopper stopper;
        drivers.add(ledHandler);

        kernel::ipc::SystemBusStatic<4> bus;
        bus.add(lookup);
        bus.add(drivers);
        bus.add(heartbeat);
        bus.add(stopper);
        bus.makeActive();

        kernel::nps::SchedulerStatic<4> scheduler(tick);
        scheduler.add(lookup);
        scheduler.add(drivers);
        scheduler.add(heartbeat);
        scheduler.add(stopper);
        scheduler.run();
    }
};

TEST(Heartbeat, TogglesTheLedAgainAndAgain)
{
    HeartbeatStatic<1024> heartbeat("heartbeat", "/dev/led", 0, 100, 1);

    run(heartbeat);

    CHECK(led.toggleCount >= 2);
    CHECK_EQUAL(0, led.onCount + led.offCount);
}

TEST(Heartbeat, TogglesTheLedOfTheGivenId)
{
    // The handler has one led, the id 1 does not exist: the first toggle fails and the heartbeat ends.
    HeartbeatStatic<1024> heartbeat("heartbeat", "/dev/led", 1, 100, 1);

    run(heartbeat);

    CHECK_EQUAL(0, led.toggleCount);
}

TEST(Heartbeat, EndsWhenTheDeviceCannotBeOpened)
{
    HeartbeatStatic<1024> heartbeat("heartbeat", "/dev/none", 0, 100, 1);

    run(heartbeat);

    CHECK_EQUAL(0, led.toggleCount);
}
