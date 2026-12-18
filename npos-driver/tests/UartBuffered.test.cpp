#include <cstring>

#include <libnpos/driver/handler/UartBuffered.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/sys/dev/Api.hpp>

#include "Fakes.hpp"
#include "Rig.hpp"

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::driver;
using namespace npos::sys::dev;

TEST_GROUP(UartBufferedDriver)
{
    static constexpr size_t RX_BUFFER = 8;
    static constexpr size_t CHUNK = 4;
    static constexpr kernel::nps::Fiber::Priority RECEIVER_PRIORITY = 6;

    rig::Rig rig;
    fake::UartInterrupt uart;
    handler::UartBufferedStatic<RX_BUFFER, CHUNK, 256> processor{"/dev/uart", uart, RECEIVER_PRIORITY};

    void setup() override
    {
        rig.drivers.add(processor);
        rig.extra = &processor.getFiber();
    }

    // What the ISR does when the UART receives bytes. The yield lets the receiver (it has the highest priority)
    // move them and start the next reception, as it does between the interrupts of a real UART.
    void deliver(const uint8_t* data, size_t size, size_t reported)
    {
        std::memcpy(uart.receiveBuffer, data, size);
        uart.interrupts.fire(hal::UartInterrupt::RECEIVE_COMPLETE, reported);
        kernel::nps::Scheduler::yield();
    }

    void deliver(const uint8_t* data, size_t size) { deliver(data, size, size); }
};

TEST(UartBufferedDriver, StartsReceivingWhenOpenedAndStopsWhenClosed)
{
    bool receivingAfterOpen = false;
    unsigned startsAfterOpen = 0;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");
        receivingAfterOpen = uart.interrupts.hasHandler();
        startsAfterOpen = uart.receiveCount;
        close(device);
    });

    CHECK(rig.finished);
    CHECK(receivingAfterOpen);
    CHECK_EQUAL(1, startsAfterOpen);
    CHECK_EQUAL(CHUNK, uart.receiveSize);
    CHECK(not uart.interrupts.hasHandler());
    CHECK_EQUAL(1, uart.deinitCount);
}

TEST(UartBufferedDriver, ReadReturnsAtOnceWhenNothingWasReceived)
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

TEST(UartBufferedDriver, ReadReturnsTheBytesThatCameBetweenTheReadsAndTheReceptionGoesOn)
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

TEST(UartBufferedDriver, ReadTakesAtMostTheRequestedLengthAndKeepsTheOrder)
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

TEST(UartBufferedDriver, TheBufferWrapsAroundWithoutLosingBytes)
{
    uint8_t buffer[RX_BUFFER] = {};
    size_t bytesRead = 0;
    uint8_t collected[15] = {};
    size_t total = 0;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");

        for(uint8_t round = 0; round < 5; ++round)
        {
            const uint8_t input[] = {uint8_t(round * 3), uint8_t(round * 3 + 1), uint8_t(round * 3 + 2)};
            deliver(input, sizeof(input));
            transciever::read(device, sizeof(buffer), buffer, bytesRead);

            for(size_t i = 0; i < bytesRead; ++i)
                collected[total++] = buffer[i];
        }
    });

    CHECK(rig.finished);
    CHECK_EQUAL(15, total);
    for(size_t i = 0; i < total; ++i)
        CHECK_EQUAL(i, collected[i]);
    CHECK_EQUAL(0, processor.getDroppedBytes());
}

TEST(UartBufferedDriver, OverwritesTheOldestBytesWhenNobodyReadsAndCountsThem)
{
    uint8_t buffer[RX_BUFFER + 4] = {};
    size_t bytesRead = 0;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");

        for(uint8_t round = 0; round < 3; ++round)
        {
            const uint8_t input[] = {uint8_t(round * 4), uint8_t(round * 4 + 1), uint8_t(round * 4 + 2), uint8_t(round * 4 + 3)};
            deliver(input, sizeof(input));
        }

        transciever::read(device, sizeof(buffer), buffer, bytesRead);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(RX_BUFFER, bytesRead);
    CHECK_EQUAL(4, buffer[0]);
    CHECK_EQUAL(11, buffer[RX_BUFFER - 1]);
    CHECK_EQUAL(4, processor.getDroppedBytes());
}

TEST(UartBufferedDriver, TakesNoMoreThanTheChunkEvenIfTheHardwareReportsMore)
{
    const uint8_t input[] = {1, 2, 3, 4};
    uint8_t buffer[RX_BUFFER] = {};
    size_t bytesRead = 0;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");

        deliver(input, sizeof(input), 100);
        transciever::read(device, sizeof(buffer), buffer, bytesRead);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(CHUNK, bytesRead);
}

TEST(UartBufferedDriver, StartsTheReceptionAgainAfterAnErrorOfTheReception)
{
    unsigned starts = 0;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");

        uart.interrupts.fire(hal::UartInterrupt::ERROR);
        kernel::nps::Scheduler::yield();
        starts = uart.receiveCount;
    });

    CHECK(rig.finished);
    CHECK_EQUAL(2, starts);
}

TEST(UartBufferedDriver, ReadTriesToStartTheReceptionAgainWhenItFailedEarlier)
{
    const uint8_t input[] = {1};
    uint8_t buffer[4] = {};
    size_t bytesRead = 99;

    rig.run([&] {
        Device device;
        open(device, "/dev/uart");

        uart.receiveOk = false;
        deliver(input, sizeof(input));
        uart.receiveOk = true;
        transciever::read(device, sizeof(buffer), buffer, bytesRead);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(1, bytesRead);
    CHECK_EQUAL(3, uart.receiveCount);
}

TEST(UartBufferedDriver, WritesWhileTheReceptionGoesOn)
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
        while(uart.receiveBuffer == nullptr or not uart.interrupts.hasHandler())
            kernel::nps::Scheduler::yield();

        deliver(incoming, sizeof(incoming));
        uart.interrupts.fire(hal::UartInterrupt::TRANSMIT_COMPLETE);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::SUCCESS, written);
    CHECK_EQUAL(3, uart.transmitted.size());
    CHECK_EQUAL(2, bytesRead);
    CHECK_EQUAL(0x21, buffer[0]);
}

TEST(UartBufferedDriver, ReportsAnErrorOfTheTransmission)
{
    Status written = Status::SUCCESS;
    const uint8_t data[] = {1};

    rig.runWithInterrupts([&] {
        Device device;
        open(device, "/dev/uart");
        written = transciever::write(device, data);
    }, [&] {
        while(not uart.interrupts.fire(hal::UartInterrupt::ERROR))
            kernel::nps::Scheduler::yield();
    });

    CHECK_EQUAL(Status::DEVICE_ERROR, written);
}

TEST(UartBufferedDriver, ReportsAHardwareThatDoesNotStartTheTransmission)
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
}

TEST(UartBufferedDriver, OpenFailsWhenTheReceptionCannotStart)
{
    uart.receiveOk = false;
    Status status = Status::SUCCESS;

    rig.run([&] {
        Device device;
        status = open(device, "/dev/uart");
    });

    CHECK(rig.finished);
    CHECK_EQUAL(Status::INIT_FAILURE, status);
    CHECK(not uart.interrupts.hasHandler());
    CHECK_EQUAL(uart.initCount, uart.deinitCount);
}

TEST(UartBufferedDriver, BytesFromTheEarlierOpenAreNotReturnedAfterReopening)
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
