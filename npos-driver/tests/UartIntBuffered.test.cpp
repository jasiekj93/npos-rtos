#include <cstring>

#include <libnpos/driver/port/UartIntBuffered.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/sys/dev/Api.hpp>

#include "Fakes.hpp"
#include "Rig.hpp"

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::driver;
using namespace npos::sys::dev;

namespace
{
    // The port polls its interrupts and messages, it needs a few ticks to notice the interrupt.
    constexpr kernel::Tick POLL_TICKS = 4;
}

TEST_GROUP(UartIntBufferedPort)
{
    static constexpr size_t CHUNK = port::UartIntBuffered::DEFAULT_RX_BUFFER_SIZE;
    static constexpr size_t QUEUE = port::UartIntBuffered::DEFAULT_RX_QUEUE_SIZE;

    rig::Rig rig;
    fake::UartInterrupt uart;
    port::UartIntBufferedStatic<1024, 4, QUEUE, CHUNK> port{"/dev/uart", uart, 6};

    void setup() override
    {
        rig.extra = &port;
    }

    // What the ISR does when the UART receives bytes. The sleep lets the port move them and start the next reception.
    void deliver(const uint8_t* data, size_t size, size_t reported, hal::UartInterrupt::Event event = hal::UartInterrupt::RECEIVE_COMPLETE)
    {
        std::memcpy(uart.receiveBuffer, data, size);
        uart.rx.fire(event, reported);
        kernel::nps::Scheduler::sleep(POLL_TICKS);
    }

    void deliver(const uint8_t* data, size_t size) { deliver(data, size, size); }
};

TEST(UartIntBufferedPort, StartsReceivingWhenOpenedAndStopsWhenClosed)
{
    bool receivingAfterOpen = false;
    unsigned startsAfterOpen = 0;
    Status closed = Status::SYSTEM_ERROR;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");
        receivingAfterOpen = uart.rx.hasHandler();
        startsAfterOpen = uart.receiveCount;
        closed = close(device);
    });

    CHECK(rig.finished);
    CHECK(receivingAfterOpen);
    CHECK_EQUAL(1, startsAfterOpen);
    CHECK_EQUAL(CHUNK, uart.receiveSize);
    CHECK_EQUAL(Status::SUCCESS, closed);
    CHECK(not uart.rx.hasHandler());
    CHECK_EQUAL(1, uart.deinitCount);
}

TEST(UartIntBufferedPort, OpenedAgainByTheOwnerIsRefused)
{
    Status second = Status::SUCCESS;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");
        second = open(device, "/dev/uart");
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::ALREADY_OPENED, second);
    CHECK_EQUAL(1, uart.initCount);
}

TEST(UartIntBufferedPort, OpenFailsWhenTheUartDoesNotInitialize)
{
    uart.initOk = false;
    Status status = Status::SUCCESS;

    rig.run([&] {
        Device device;
        status = open(device, "/dev/uart");
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::INIT_FAILURE, status);
    CHECK_EQUAL(0, uart.receiveCount);
}

TEST(UartIntBufferedPort, OpenFailsWhenTheReceptionCannotStart)
{
    uart.receiveOk = false;
    Status status = Status::SUCCESS;

    rig.run([&] {
        Device device;
        status = open(device, "/dev/uart");
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::INIT_FAILURE, status);
    CHECK(not uart.rx.hasHandler());
    CHECK_EQUAL(uart.initCount, uart.deinitCount);
}

TEST(UartIntBufferedPort, ReadReturnsAtOnceWhenNothingWasReceived)
{
    Status status = Status::SYSTEM_ERROR;
    uint8_t buffer[4] = {};
    size_t bytesRead = 99;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");
        status = transciever::read(device, sizeof(buffer), buffer, bytesRead);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::SUCCESS, status);
    CHECK_EQUAL(0, bytesRead);
}

TEST(UartIntBufferedPort, ReadReturnsTheBytesThatCameBetweenTheReadsAndTheReceptionGoesOn)
{
    const uint8_t first[] = {1, 2, 3};
    const uint8_t second[] = {4, 5};
    uint8_t buffer[8] = {};
    size_t bytesRead = 99;
    unsigned starts = 0;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");

        deliver(first, sizeof(first));
        deliver(second, sizeof(second));
        starts = uart.receiveCount;
        transciever::read(device, sizeof(buffer), buffer, bytesRead);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(3, starts);
    CHECK_EQUAL(5, bytesRead);
    CHECK_EQUAL(1, buffer[0]);
    CHECK_EQUAL(3, buffer[2]);
    CHECK_EQUAL(5, buffer[4]);
}

TEST(UartIntBufferedPort, ReadTakesAtMostTheRequestedLengthAndKeepsTheOrder)
{
    const uint8_t input[] = {10, 11, 12, 13};
    uint8_t buffer[4] = {};
    size_t firstRead = 99, secondRead = 99;
    uint8_t firstBytes[2] = {}, secondBytes[4] = {};

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");

        deliver(input, sizeof(input));
        transciever::read(device, 2, buffer, firstRead);
        firstBytes[0] = buffer[0];
        firstBytes[1] = buffer[1];
        transciever::read(device, sizeof(buffer), buffer, secondRead);
        for(size_t i = 0; i < secondRead; ++i)
            secondBytes[i] = buffer[i];
    });

    CHECK(rig.finished);
    CHECK_EQUAL(2, firstRead);
    CHECK_EQUAL(10, firstBytes[0]);
    CHECK_EQUAL(11, firstBytes[1]);
    CHECK_EQUAL(2, secondRead);
    CHECK_EQUAL(12, secondBytes[0]);
    CHECK_EQUAL(13, secondBytes[1]);
}

TEST(UartIntBufferedPort, DropsTheOldestBytesWhenTheQueueIsFull)
{
    uint8_t chunk[CHUNK];
    static uint8_t all[QUEUE];
    size_t bytesRead = 0;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");

        // One chunk more than the queue holds.
        for(uint8_t round = 0; round <= QUEUE / CHUNK; ++round)
        {
            std::memset(chunk, round + 1, sizeof(chunk));
            deliver(chunk, sizeof(chunk));
        }

        transciever::read(device, sizeof(all), all, bytesRead);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(QUEUE, bytesRead);
    CHECK_EQUAL(2, all[0]);
    CHECK_EQUAL(QUEUE / CHUNK + 1, all[QUEUE - 1]);
}

TEST(UartIntBufferedPort, TakesNoMoreThanTheBufferEvenIfTheHardwareReportsMore)
{
    uint8_t input[CHUNK] = {};
    uint8_t buffer[2 * CHUNK] = {};
    size_t bytesRead = 0;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");

        deliver(input, sizeof(input), 3 * CHUNK);
        transciever::read(device, sizeof(buffer), buffer, bytesRead);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(CHUNK, bytesRead);
}

TEST(UartIntBufferedPort, KeepsTheBytesOfAFailedReceptionAndReportsTheErrorOnceAfterThem)
{
    const uint8_t input[] = {7, 8, 9};
    uint8_t buffer[8] = {};
    size_t firstRead = 99, secondRead = 99, thirdRead = 99;
    Status first = Status::SYSTEM_ERROR, second = Status::SYSTEM_ERROR, third = Status::SYSTEM_ERROR;
    unsigned starts = 0;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");

        deliver(input, sizeof(input), sizeof(input), hal::UartInterrupt::ERROR);
        starts = uart.receiveCount;

        first = transciever::read(device, sizeof(buffer), buffer, firstRead);
        second = transciever::read(device, sizeof(buffer), buffer, secondRead);
        third = transciever::read(device, sizeof(buffer), buffer, thirdRead);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(2, starts);
    CHECK_EQUAL(Status::SUCCESS, first);
    CHECK_EQUAL(3, firstRead);
    CHECK_EQUAL(Status::DEVICE_ERROR, second);
    CHECK_EQUAL(0, secondRead);
    CHECK_EQUAL(Status::SUCCESS, third);
    CHECK_EQUAL(0, thirdRead);
}

TEST(UartIntBufferedPort, TriesToStartTheReceptionAgainWhenItFailedEarlier)
{
    const uint8_t input[] = {1};
    uint8_t buffer[4] = {};
    size_t bytesRead = 99;
    unsigned startsWhenBroken = 0;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");

        uart.receiveOk = false;
        deliver(input, sizeof(input));
        startsWhenBroken = uart.receiveCount;

        uart.receiveOk = true;
        kernel::nps::Scheduler::sleep(POLL_TICKS);
        transciever::read(device, sizeof(buffer), buffer, bytesRead);
    });

    CHECK(rig.finished);
    CHECK(startsWhenBroken >= 2);
    CHECK(uart.receiveCount > startsWhenBroken);
    CHECK(uart.rx.hasHandler());
    CHECK_EQUAL(1, bytesRead);
}

TEST(UartIntBufferedPort, WritesWhileTheReceptionGoesOn)
{
    Status written = Status::SYSTEM_ERROR;
    const uint8_t data[] = {9, 8, 7};
    const uint8_t incoming[] = {0x21, 0x22};
    uint8_t buffer[4] = {};
    size_t bytesRead = 0;

    rig.runWithInterrupts([&] {
        Device device;
        open(device, "/dev/uart");
        written = transciever::write(device, data);
        transciever::read(device, sizeof(buffer), buffer, bytesRead);
    }, [&] {
        // The system waits for the end of the transmission, the UART receives meanwhile.
        while(uart.receiveBuffer == nullptr or not uart.rx.hasHandler() or not uart.tx.hasHandler())
            kernel::nps::Scheduler::yield();

        deliver(incoming, sizeof(incoming));
        uart.tx.fire(hal::UartInterrupt::TRANSMIT_COMPLETE);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::SUCCESS, written);
    CHECK_EQUAL(3, uart.transmitted.size());
    CHECK_EQUAL(8, uart.transmitted[1]);
    CHECK_EQUAL(2, bytesRead);
    CHECK_EQUAL(0x21, buffer[0]);
    CHECK(not uart.tx.hasHandler());
}

TEST(UartIntBufferedPort, ReportsAnErrorOfTheTransmission)
{
    Status written = Status::SUCCESS;
    const uint8_t data[] = {1};

    rig.runWithInterrupts([&] {
        Device device;
        open(device, "/dev/uart");
        written = transciever::write(device, data);
    }, [&] {
        while(not uart.tx.fire(hal::UartInterrupt::ERROR))
            kernel::nps::Scheduler::yield();
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::DEVICE_ERROR, written);
}

TEST(UartIntBufferedPort, ReportsAHardwareThatDoesNotStartTheTransmission)
{
    uart.transmitOk = false;
    Status written = Status::SUCCESS;
    const uint8_t data[] = {1};

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");
        written = transciever::write(device, data);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::DEVICE_ERROR, written);
    CHECK(not uart.tx.hasHandler());
}

TEST(UartIntBufferedPort, AnEmptyWriteSucceedsWithoutTouchingTheHardware)
{
    uart.transmitOk = false;
    Status written = Status::SYSTEM_ERROR;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");
        written = transciever::write(device, etl::span<const uint8_t>());
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::SUCCESS, written);
    CHECK_EQUAL(0, uart.tx.setCount);
}

TEST(UartIntBufferedPort, BytesFromTheEarlierOpenAreNotReturnedAfterReopening)
{
    const uint8_t stale[] = {1, 2};
    uint8_t buffer[4] = {};
    size_t bytesRead = 99;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");
        deliver(stale, sizeof(stale));
        close(device);

        open(device, "/dev/uart");
        transciever::read(device, sizeof(buffer), buffer, bytesRead);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(0, bytesRead);
}
