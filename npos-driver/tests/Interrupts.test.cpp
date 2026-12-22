#include <libnpos/driver/Wfi.hpp>
#include <libnpos/driver/handler/HashProcessor.hpp>
#include <libnpos/driver/handler/UartInterrupt.hpp>
#include <libnpos/sys/dev/Api.hpp>
#include <libnpos/sys/dev/msg/Hash.hpp>
#include <libnpos/kernel/ipc/SystemBus.hpp>

#include "Fakes.hpp"
#include "Rig.hpp"

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::driver;
using namespace npos::sys::dev;

namespace
{
    // The interrupt comes only when the system has nothing else to do, so the driver is already waiting for it.
    // The loop is for the case the handler is not set yet.
    template<typename Fire>
    void raise(Fire&& fire)
    {
        while(not fire())
            kernel::nps::Scheduler::yield();
    }
}

TEST_GROUP(HashDriver)
{
    rig::Rig rig;
    fake::Hash hash;
    handler::HashProcessor processor{"/dev/hash", hash};

    void setup() override
    {
        rig.drivers.add(processor);
    }
};

TEST(HashDriver, ComputesTheDigestWhenTheHardwareFinishesAtOnce)
{
    Status status = Status::SYSTEM_ERROR;
    uint8_t digest[32] = {};
    const uint8_t input[] = {1, 2, 3};

    rig.run([&] {
        Device device;
        open(device, "/dev/hash");
        status = hash::compute(device, input, digest);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::SUCCESS, status);
    CHECK_EQUAL(fake::Hash::DIGEST_BYTE, digest[0]);
    CHECK_EQUAL(fake::Hash::DIGEST_BYTE, digest[31]);
    CHECK_EQUAL(3, hash.lastInputSize);
    CHECK(not hash.interrupts.hasHandler());
}

TEST(HashDriver, WaitsForTheInterruptOfTheHardware)
{
    hash.deferred = true;
    Status status = Status::SYSTEM_ERROR;
    uint8_t digest[32] = {};
    bool handlerSetWhenWaiting = false;

    rig.runWithInterrupts([&] {
        Device device;
        open(device, "/dev/hash");
        status = hash::compute(device, {}, digest);
    }, [&] {
        handlerSetWhenWaiting = hash.interrupts.hasHandler();
        raise([&] { return hash.interrupts.fire(fake::Hash::DIGEST_COMPLETE); });
    });

    CHECK(rig.finished);
    CHECK(handlerSetWhenWaiting);
    CHECK_EQUAL(Status::SUCCESS, status);
    CHECK(not hash.interrupts.hasHandler());
}

TEST(HashDriver, ReportsAnErrorOfTheHardware)
{
    hash.overrideEvent = true;
    hash.event = fake::Hash::ERROR;
    Status status = Status::SUCCESS;
    uint8_t digest[32] = {};

    rig.run([&] {
        Device device;
        open(device, "/dev/hash");
        status = hash::compute(device, {}, digest);
    });

    CHECK_EQUAL(Status::DEVICE_ERROR, status);
}

TEST(HashDriver, AnEventThatDoesNotMatchTheOperationIsAnError)
{
    hash.overrideEvent = true;
    Status compute = Status::SUCCESS, accumulate = Status::SUCCESS, unknown = Status::SUCCESS;
    uint8_t digest[32] = {};
    const uint8_t chunk[4] = {};

    rig.run([&] {
        Device device;
        open(device, "/dev/hash");

        hash.event = fake::Hash::INPUT_COMPLETE;
        compute = hash::compute(device, {}, digest);

        hash.event = fake::Hash::DIGEST_COMPLETE;
        accumulate = hash::accumulate(device, chunk);

        hash.event = static_cast<hal::Hash::Event>(0x7F);
        unknown = hash::compute(device, {}, digest);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::DEVICE_ERROR, compute);
    CHECK_EQUAL(Status::DEVICE_ERROR, accumulate);
    CHECK_EQUAL(Status::DEVICE_ERROR, unknown);
}

TEST(HashDriver, ReportsAHardwareThatDoesNotStart)
{
    hash.startOk = false;
    Status status = Status::SUCCESS;
    uint8_t digest[32] = {};

    rig.run([&] {
        Device device;
        open(device, "/dev/hash");
        status = hash::compute(device, {}, digest);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::DEVICE_ERROR, status);
    CHECK(not hash.interrupts.hasHandler());
}

TEST(HashDriver, RefusesAnOutputOfAWrongSize)
{
    Status compute = Status::SUCCESS, end = Status::SUCCESS;
    uint8_t digest[16] = {};

    rig.run([&] {
        Device device;
        open(device, "/dev/hash");
        compute = hash::compute(device, {}, digest);

        Sha256 sha;
        etl::span<uint8_t> wrong(sha.data(), 8);
        msg::Hash message(device, msg::Hash::ACCUMULATE_END, {}, wrong);
        kernel::ipc::SystemBus::getCurrentPort()->send(message, device.port);
        end = message.getStatus();
    });

    CHECK_EQUAL(Status::INVALID_PARAMETER, compute);
    CHECK_EQUAL(Status::INVALID_PARAMETER, end);
    CHECK_EQUAL(0, hash.startCount + hash.endCount);
}

TEST(HashDriver, AccumulatesTheChunksAndEndsWithTheLastOne)
{
    Status first = Status::SYSTEM_ERROR, second = Status::SYSTEM_ERROR, end = Status::SYSTEM_ERROR;
    Sha256 digest{};
    const uint8_t chunk[8] = {};

    rig.run([&] {
        Device device;
        open(device, "/dev/hash");
        first = hash::accumulate(device, chunk);
        second = hash::accumulate(device, chunk);
        end = hash::accumulateEnd(device, etl::span<const uint8_t>(chunk, 5), digest);
    });

    CHECK_EQUAL(Status::SUCCESS, first);
    CHECK_EQUAL(Status::SUCCESS, second);
    CHECK_EQUAL(Status::SUCCESS, end);
    CHECK_EQUAL(2, hash.accumulateCount);
    CHECK_EQUAL(1, hash.endCount);
    CHECK_EQUAL(5, hash.lastInputSize);
    CHECK_EQUAL(fake::Hash::DIGEST_BYTE, digest[17]);
}

TEST(HashDriver, AccumulateWaitsForTheInterruptUnlessTheHardwareIsDone)
{
    hash.deferred = true;
    Status waited = Status::SYSTEM_ERROR, atOnce = Status::SYSTEM_ERROR;
    const uint8_t chunk[4] = {};

    rig.runWithInterrupts([&] {
        Device device;
        open(device, "/dev/hash");
        waited = hash::accumulate(device, chunk);

        hash.finishedAtOnce = true;
        atOnce = hash::accumulate(device, chunk);
    }, [&] {
        raise([&] { return hash.interrupts.fire(fake::Hash::INPUT_COMPLETE); });
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::SUCCESS, waited);
    CHECK_EQUAL(Status::SUCCESS, atOnce);
    CHECK_EQUAL(2, hash.accumulateCount);
}

TEST(HashDriver, ReportsAHardwareThatRefusesAChunk)
{
    hash.accumulateOk = false;
    Status status = Status::SUCCESS;
    const uint8_t chunk[4] = {};

    rig.run([&] {
        Device device;
        open(device, "/dev/hash");
        status = hash::accumulate(device, chunk);
    });

    CHECK_EQUAL(Status::DEVICE_ERROR, status);
    CHECK(not hash.interrupts.hasHandler());
}

TEST(HashDriver, InitializesTheHardwareOnOpenAndDeinitializesItOnClose)
{
    rig.run([&] {
        Device device;
        open(device, "/dev/hash");
        close(device);
    });

    CHECK_EQUAL(1, hash.initCount);
    CHECK_EQUAL(1, hash.deinitCount);
}

TEST(HashDriver, FailedInitializationFailsTheOpen)
{
    hash.initOk = false;
    Status status = Status::SUCCESS;

    rig.run([&] {
        Device device;
        status = open(device, "/dev/hash");
    });

    CHECK_EQUAL(Status::INIT_FAILURE, status);
}

TEST_GROUP(UartInterruptDriver)
{
    rig::Rig rig;
    fake::UartInterrupt uart;
    handler::UartInterrupt processor{"/dev/uart", uart};

    void setup() override
    {
        rig.drivers.add(processor);
    }
};

TEST(UartInterruptDriver, WritesWhenTheTransmissionCompletes)
{
    Status status = Status::SYSTEM_ERROR;
    const uint8_t data[] = {9, 8, 7};

    rig.runWithInterrupts([&] {
        Device device;
        open(device, "/dev/uart");
        status = transciever::write(device, data);
    }, [&] {
        raise([&] { return uart.tx.fire(hal::UartInterrupt::TRANSMIT_COMPLETE); });
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::SUCCESS, status);
    CHECK_EQUAL(3, uart.transmitted.size());
    CHECK_EQUAL(8, uart.transmitted[1]);
    CHECK(not uart.tx.hasHandler());
}

TEST(UartInterruptDriver, ReadsAsMuchAsTheHardwareReports)
{
    Status status = Status::SYSTEM_ERROR;
    uint8_t buffer[4] = {};
    size_t bytesRead = 99;

    rig.runWithInterrupts([&] {
        Device device;
        open(device, "/dev/uart");
        status = transciever::read(device, 4, buffer, bytesRead);
    }, [&] {
        raise([&] { return uart.receiveBuffer != nullptr and uart.rx.hasHandler(); });
        uart.receiveBuffer[0] = 0x11;
        uart.receiveBuffer[1] = 0x22;
        uart.rx.fire(hal::UartInterrupt::RECEIVE_COMPLETE, 2);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::SUCCESS, status);
    CHECK_EQUAL(2, bytesRead);
    CHECK_EQUAL(0x11, buffer[0]);
    CHECK_EQUAL(0x22, buffer[1]);
    CHECK_EQUAL(4, uart.receiveSize);
}

TEST(UartInterruptDriver, ReportsAnErrorOfTheHardware)
{
    Status status = Status::SUCCESS;
    uint8_t buffer[4] = {};
    size_t bytesRead = 99;

    rig.runWithInterrupts([&] {
        Device device;
        open(device, "/dev/uart");
        status = transciever::read(device, 4, buffer, bytesRead);
    }, [&] {
        raise([&] { return uart.rx.fire(hal::UartInterrupt::ERROR); });
    });

    CHECK_EQUAL(Status::DEVICE_ERROR, status);
    CHECK_EQUAL(0, bytesRead);
}

TEST(UartInterruptDriver, AnEventOfTheOtherDirectionIsAnError)
{
    Status status = Status::SUCCESS;
    uint8_t buffer[4] = {};
    size_t bytesRead = 99;

    rig.runWithInterrupts([&] {
        Device device;
        open(device, "/dev/uart");
        status = transciever::read(device, 4, buffer, bytesRead);
    }, [&] {
        raise([&] { return uart.rx.fire(hal::UartInterrupt::TRANSMIT_COMPLETE); });
    });

    CHECK_EQUAL(Status::DEVICE_ERROR, status);
    CHECK_EQUAL(0, bytesRead);
}

TEST(UartInterruptDriver, ReportsAHardwareThatDoesNotStart)
{
    uart.transmitOk = false;
    uart.receiveOk = false;
    Status written = Status::SUCCESS, read = Status::SUCCESS;
    uint8_t buffer[2] = {};
    size_t bytesRead = 99;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");
        written = transciever::write(device, buffer);
        read = transciever::read(device, 2, buffer, bytesRead);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::DEVICE_ERROR, written);
    CHECK_EQUAL(Status::DEVICE_ERROR, read);
    CHECK(not uart.rx.hasHandler());
    CHECK(not uart.tx.hasHandler());
}

namespace
{
    class Source : public Interruptable
    {
    public:
        void setInterruptHandler(Interrupt* handler, Channel channel = 0) override { interrupts.set(handler); lastChannel = channel; }
        void clearInterruptHandler(Channel channel = 0) override { interrupts.clear(); lastChannel = channel; }

        fake::Interrupts interrupts;
        Channel lastChannel = 0;
    };

    using Result = etl::optional<Interrupt>;

    Source source;
    bool startResult = true;
    bool startSawHandler = false;
    Result result;
    bool waiterFinished = false;
    Channel waitChannel = 0;

    void waiterEntry(void*)
    {
        result = waitForInterrupt(source, [] {
            startSawHandler = source.interrupts.hasHandler();
            return startResult;
        }, waitChannel);
        waiterFinished = true;
    }

    void interruptEntry(void*)
    {
        raise([] { return source.interrupts.fire(7, 42); });
    }
}

TEST_GROUP(WaitForInterrupt)
{
    rig::FakeTickSource tick;
    kernel::nps::SchedulerStatic<2> scheduler{tick};
    kernel::nps::FiberStatic<1024> waiter{"waiter", waiterEntry, nullptr, 5};
    kernel::nps::FiberStatic<1024> isr{"isr", interruptEntry, nullptr, 1};

    void setup() override
    {
        source = Source();
        startResult = true;
        startSawHandler = false;
        result = etl::nullopt;
        waiterFinished = false;
        waitChannel = 0;
        scheduler.add(waiter);
    }
};

TEST(WaitForInterrupt, ReturnsTheInterruptTheIsrFilled)
{
    scheduler.add(isr);
    scheduler.run();

    CHECK(waiterFinished);
    CHECK(result.has_value());
    CHECK_EQUAL(7, result->code);
    CHECK_EQUAL(42, result->value);
    CHECK(result->handled);
}

TEST(WaitForInterrupt, SetsTheHandlerBeforeTheStartAndClearsItAfterTheInterrupt)
{
    scheduler.add(isr);
    scheduler.run();

    CHECK(startSawHandler);
    CHECK_EQUAL(1, source.interrupts.setCount);
    CHECK_EQUAL(1, source.interrupts.clearCount);
    CHECK(not source.interrupts.hasHandler());
}

TEST(WaitForInterrupt, DoesNotWaitWhenTheStartFails)
{
    startResult = false;
    scheduler.run();

    CHECK(waiterFinished);
    CHECK(not result.has_value());
    CHECK_EQUAL(1, source.interrupts.clearCount);
    CHECK(not source.interrupts.hasHandler());
}

TEST(WaitForInterrupt, UsesTheGivenChannelToSetAndToClearTheHandler)
{
    waitChannel = 1;
    scheduler.add(isr);
    scheduler.run();

    CHECK(waiterFinished);
    CHECK_EQUAL(1, source.lastChannel);
}
