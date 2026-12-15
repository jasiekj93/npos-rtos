#include <libnpos/driver/handler/BackupStore.hpp>
#include <libnpos/driver/handler/HashProcessor.hpp>
#include <libnpos/driver/handler/LedHandler.hpp>
#include <libnpos/driver/handler/UartInterrupt.hpp>
#include <libnpos/sys/dev/Api.hpp>

#include "Fakes.hpp"
#include "Rig.hpp"

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::driver;
using namespace npos::sys::dev;

// The driver port with the real sys api on the other side: the lookup finds the handler by name, the requests
// go through the bus. The run() function of the rig can't use CHECKs, the results are checked after it.
TEST_GROUP(DriverPort)
{
    rig::Rig rig;

    fake::Led led;
    etl::vector<hal::Led*, 1> ledStorage;
    handler::LedHandler ledHandler{"/dev/led", ledStorage};
    fake::BackupRegisters registers;
    handler::BackupStore backupHandler{"/dev/backup", registers};

    void setup() override
    {
        ledStorage.push_back(&led);
        rig.drivers.add(ledHandler);
        rig.drivers.add(backupHandler);
    }
};

TEST(DriverPort, SendsARequestToTheHandlerOfTheDevice)
{
    Status openLed = Status::SYSTEM_ERROR, openBackup = Status::SYSTEM_ERROR, written = Status::SYSTEM_ERROR,
        read = Status::SYSTEM_ERROR, toggled = Status::SYSTEM_ERROR;
    uint32_t value = 0;

    rig.run([&] {
        Device leds, backup;
        openLed = open(leds, "/dev/led");
        openBackup = open(backup, "/dev/backup");
        written = backup::write(backup, 5, 0xBEEF);
        read = backup::read(backup, 5, value);
        toggled = led::toggle(leds, 0);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::SUCCESS, openLed);
    CHECK_EQUAL(Status::SUCCESS, openBackup);
    CHECK_EQUAL(Status::SUCCESS, written);
    CHECK_EQUAL(Status::SUCCESS, read);
    CHECK_EQUAL(Status::SUCCESS, toggled);
    CHECK_EQUAL(0xBEEF, value);
    CHECK_EQUAL(0xBEEF, registers.values[5]);
    CHECK_EQUAL(1, led.toggleCount);
    CHECK_EQUAL(0, led.onCount + led.offCount);
}

TEST(DriverPort, OpenGivesTheOidOfTheHandlerInTheDriverPort)
{
    Device leds{kernel::ipc::NULL_OID}, backup{kernel::ipc::NULL_OID};

    rig.run([&] {
        open(leds, "/dev/led");
        open(backup, "/dev/backup");
    });

    CHECK_EQUAL(rig::Rig::DRIVERS, leds.port);
    CHECK_EQUAL(0, leds.object);
    CHECK_EQUAL(rig::Rig::DRIVERS, backup.port);
    CHECK_EQUAL(1, backup.object);
}

TEST(DriverPort, OpenOfAnUnknownNameFails)
{
    Status status = Status::SUCCESS;

    rig.run([&] {
        Device device;
        status = open(device, "/dev/nothing");
    });

    CHECK_EQUAL(Status::NO_DEVICE, status);
}

TEST(DriverPort, ARequestToADeviceThatDoesNotExistIsNoDevice)
{
    Status status = Status::SUCCESS;

    rig.run([&] {
        Device device{rig::Rig::DRIVERS, 9};
        status = led::on(device, 0);
    });

    CHECK_EQUAL(Status::NO_DEVICE, status);
    CHECK_EQUAL(0, led.onCount);
}

TEST(DriverPort, ARequestToADeviceThatIsNotOpenedIsNotInitialized)
{
    Status status = Status::SUCCESS;

    rig.run([&] {
        Device device{rig::Rig::DRIVERS, 0};
        status = led::on(device, 0);
    });

    CHECK_EQUAL(Status::NOT_INITIALIZED, status);
    CHECK_EQUAL(0, led.onCount);
}

TEST(DriverPort, AMessageTheHandlerDoesNotAcceptIsNotSupported)
{
    Status status = Status::SUCCESS;

    rig.run([&] {
        Device leds;
        uint32_t value = 0;
        open(leds, "/dev/led");
        status = backup::read(leds, 0, value);
    });

    CHECK_EQUAL(Status::NOT_SUPPORTED, status);
}

TEST(DriverPort, ADeviceCanBeClosedAndOpenedAgain)
{
    Status closed = Status::SYSTEM_ERROR, reopened = Status::SYSTEM_ERROR, afterClose = Status::SYSTEM_ERROR;
    bool accessAfterClose = true, accessAfterReopen = false;
    Device device{kernel::ipc::NULL_OID};

    rig.run([&] {
        open(device, "/dev/backup");
        auto oid = device;
        closed = close(device);
        accessAfterClose = registers.enabled;

        uint32_t value = 0;
        afterClose = backup::read(oid, 0, value);

        reopened = open(device, "/dev/backup");
        accessAfterReopen = registers.enabled;
    });

    CHECK_EQUAL(Status::SUCCESS, closed);
    CHECK(not accessAfterClose);
    CHECK_EQUAL(Status::NOT_INITIALIZED, afterClose);
    CHECK_EQUAL(Status::SUCCESS, reopened);
    CHECK(accessAfterReopen);
}

TEST(DriverPort, OpenTwiceFromTheSamePortIsAnError)
{
    Status second = Status::SUCCESS;

    rig.run([&] {
        Device first, again;
        open(first, "/dev/led");
        second = open(again, "/dev/led");
    });

    CHECK_EQUAL(Status::ALREADY_OPENED, second);
}

TEST(DriverPort, TheHandlerAfterAnotherOneGetsItsOwnRequests)
{
    fake::Hash hash;
    handler::HashProcessor processor{"/dev/hash", hash};
    rig.drivers.add(processor);

    Status status = Status::SYSTEM_ERROR;
    uint8_t digest[32] = {};
    unsigned ledCallsBefore = 0;

    rig.run([&] {
        Device device;
        open(device, "/dev/hash");
        ledCallsBefore = led.onCount + led.offCount + led.toggleCount;
        status = hash::compute(device, etl::span<const uint8_t>(), digest);
    });

    CHECK_EQUAL(Status::SUCCESS, status);
    CHECK_EQUAL(fake::Hash::DIGEST_BYTE, digest[0]);
    CHECK_EQUAL(1, hash.startCount);
    CHECK_EQUAL(0, ledCallsBefore);
}

TEST(DriverPort, RefusesHandlersWhenFull)
{
    driver::PortStatic<256, 2, 1> small("small");
    fake::BackupRegisters otherRegisters;
    handler::BackupStore other{"/dev/other", otherRegisters};

    CHECK(small.add(ledHandler));
    CHECK(not small.add(other));
}
