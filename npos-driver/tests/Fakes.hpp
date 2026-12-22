#pragma once

#include <cstring>

#include <etl/vector.h>

#include <libnpos/driver/Interrupt.hpp>
#include <libnpos/driver/hal/BackupRegisters.hpp>
#include <libnpos/driver/hal/Hash.hpp>
#include <libnpos/driver/hal/Led.hpp>
#include <libnpos/driver/hal/Rtc.hpp>
#include <libnpos/driver/hal/Uart.hpp>

namespace fake
{
    // Remembers the handler like a real peripheral does and lets the test raise the interrupt by hand.
    class Interrupts
    {
    public:
        void set(npos::driver::Interrupt* handler) { interrupt = handler; ++setCount; }
        void clear() { interrupt = nullptr; ++clearCount; }

        bool hasHandler() const { return interrupt != nullptr; }

        // What the ISR does: fills the structure and raises the flag.
        bool fire(npos::driver::Interrupt::Code code, npos::driver::Interrupt::Value value = 0)
        {
            if(interrupt == nullptr)
                return false;

            interrupt->code = code;
            interrupt->value = value;
            interrupt->handled = true;
            return true;
        }

        npos::driver::Interrupt* interrupt = nullptr;
        unsigned setCount = 0;
        unsigned clearCount = 0;
    };

    class Led : public npos::driver::hal::Led
    {
    public:
        void on() override { ++onCount; }
        void off() override { ++offCount; }
        void toggle() override { ++toggleCount; }

        unsigned onCount = 0, offCount = 0, toggleCount = 0;
    };

    class BackupRegisters : public npos::driver::hal::BackupRegisters
    {
    public:
        void enableAccess() override { enabled = true; ++enableCount; }
        void disableAccess() override { enabled = false; }

        void write(uint32_t index, uint32_t value) override { values[index] = value; }
        uint32_t read(uint32_t index) override { return values[index]; }

        bool enabled = false;
        unsigned enableCount = 0;
        uint32_t values[COUNT] = {};
    };

    class Rtc : public npos::driver::hal::Rtc
    {
    public:
        bool initialize() override { ++initCount; return initOk; }

        bool setTime(const Time& value) override { time = value; return setOk; }
        bool getTime(Time& value) override { value = time; return getOk; }
        bool setDate(const Date& value) override { date = value; return setOk; }
        bool getDate(Date& value) override { value = date; return getOk; }

        bool initOk = true;
        bool setOk = true;
        bool getOk = true;
        unsigned initCount = 0;
        Time time{0, 0, 0};
        Date date{1, 1, 0};
    };

    // Completes by itself with `event`, or waits for the test (deferred) to fire the interrupt.
    class Hash : public npos::driver::hal::Hash
    {
    public:
        static constexpr uint8_t DIGEST_BYTE = 0x5A;

        bool init() override { ++initCount; return initOk; }
        void deinit() override { ++deinitCount; }

        bool startIt(etl::span<const uint8_t> input, etl::span<uint8_t> output) override
        {
            ++startCount;
            lastInputSize = input.size();

            if(not startOk)
                return false;

            fill(output);
            return complete(Event::DIGEST_COMPLETE);
        }

        bool accumulateIt(etl::span<const uint8_t> input, bool& finished) override
        {
            ++accumulateCount;
            lastInputSize = input.size();
            finished = finishedAtOnce;

            if(not accumulateOk)
                return false;

            return finishedAtOnce ? true : complete(Event::INPUT_COMPLETE);
        }

        bool accumulateEndIt(etl::span<const uint8_t> input, etl::span<uint8_t> output) override
        {
            ++endCount;
            lastInputSize = input.size();

            if(not endOk)
                return false;

            fill(output);
            return complete(Event::DIGEST_COMPLETE);
        }

        void setInterruptHandler(npos::driver::Interrupt* handler, npos::driver::Channel = 0) override { interrupts.set(handler); }
        void clearInterruptHandler(npos::driver::Channel = 0) override { interrupts.clear(); }

        bool initOk = true, startOk = true, accumulateOk = true, endOk = true;
        bool finishedAtOnce = false;
        bool deferred = false;
        Event event = Event::DIGEST_COMPLETE;
        bool overrideEvent = false;

        unsigned initCount = 0, deinitCount = 0, startCount = 0, accumulateCount = 0, endCount = 0;
        size_t lastInputSize = 0;
        Interrupts interrupts;

    private:
        static void fill(etl::span<uint8_t> output)
        {
            for(auto& byte : output)
                byte = DIGEST_BYTE;
        }

        bool complete(Event natural)
        {
            if(not deferred)
                interrupts.fire(overrideEvent ? event : natural);

            return true;
        }
    };

    class UartPolling : public npos::driver::hal::UartPolling
    {
    public:
        bool init() override { return true; }
        void deinit() override {}

        bool transmit(const uint8_t* data, size_t size) override
        {
            transmitted.assign(data, data + size);
            return transmitOk;
        }

        bool receive(uint8_t* data, size_t size) override
        {
            for(size_t i = 0; i < size; ++i)
                data[i] = static_cast<uint8_t>(0x30 + i);

            lastReceiveSize = size;
            return receiveOk;
        }

        size_t receiveAvailable() const override { return 0; }
        size_t transmitAvailable() const override { return 0; }

        bool transmitOk = true, receiveOk = true;
        size_t lastReceiveSize = 0;
        etl::vector<uint8_t, 16> transmitted;
    };

    class UartInterrupt : public npos::driver::hal::UartInterrupt
    {
    public:
        bool init() override { ++initCount; return initOk; }
        void deinit() override { ++deinitCount; }

        bool transmitIt(const uint8_t* data, size_t size) override
        {
            transmitted.assign(data, data + size);
            return transmitOk;
        }

        bool receiveIt(uint8_t* data, size_t size) override
        {
            receiveBuffer = data;
            receiveSize = size;
            ++receiveCount;
            return receiveOk;
        }

        void setInterruptHandler(npos::driver::Interrupt* handler, npos::driver::Channel channel = 0) override { channelInterrupts(channel).set(handler); }
        void clearInterruptHandler(npos::driver::Channel channel = 0) override { channelInterrupts(channel).clear(); }

        bool initOk = true, transmitOk = true, receiveOk = true;
        unsigned initCount = 0, deinitCount = 0, receiveCount = 0;
        uint8_t* receiveBuffer = nullptr;
        size_t receiveSize = 0;
        etl::vector<uint8_t, 16> transmitted;
        Interrupts rx;
        Interrupts tx;

    private:
        Interrupts& channelInterrupts(npos::driver::Channel channel)
        {
            return channel == Channel::TRANSMIT ? tx : rx;
        }
    };
}
