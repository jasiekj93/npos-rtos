#pragma once

/**
 * @file FakeHash.hpp
 * @author Adrian Szczepanski
 * @date 15-12-2026
 */

#include <etl/vector.h>

#include <libnpos/driver/hal/Hash.hpp>

namespace mock
{
    // A hash that remembers how it was fed. The digest is a row of DIGEST_BYTE, the tests check the order and the
    // sizes of the chunks, and that the whole content got in.
    class FakeHash : public npos::driver::hal::Hash
    {
    public:
        static constexpr size_t MAX_FED = 4096;
        static constexpr uint8_t DIGEST_BYTE = 0xAB;

        struct Call
        {
            enum Kind { ACCUMULATE, END } kind;
            size_t size;
        };

        bool init() override { initCount++; return true; }
        void deinit() override { deinitCount++; }

        bool startIt(etl::span<const uint8_t>, etl::span<uint8_t>) override { return false; }

        bool accumulateIt(etl::span<const uint8_t> input, bool& finished) override
        {
            record(Call::ACCUMULATE, input);
            finished = false;

            if(failAccumulates > 0)
            {
                failAccumulates--;
                return false;
            }

            return complete(Event::INPUT_COMPLETE);
        }

        bool accumulateEndIt(etl::span<const uint8_t> input, etl::span<uint8_t> output) override
        {
            record(Call::END, input);

            if(failEnd or output.size() != DIGEST_SIZE)
                return false;

            for(auto& byte : output)
                byte = DIGEST_BYTE;

            return complete(Event::DIGEST_COMPLETE);
        }

        void setInterruptHandler(npos::driver::Interrupt* value, npos::driver::Channel = 0) override { handler = value; }
        void clearInterruptHandler(npos::driver::Channel = 0) override { handler = nullptr; }

        etl::vector<Call, 32> calls;
        etl::vector<uint8_t, MAX_FED> fed;
        size_t failAccumulates = 0;
        bool failEnd = false;
        int initCount = 0;
        int deinitCount = 0;

    private:
        void record(Call::Kind kind, etl::span<const uint8_t> input)
        {
            // A test that feeds more than the buffers hold would write over the members that follow.
            if(calls.full() or fed.available() < input.size())
                return;

            calls.push_back(Call{kind, input.size()});

            for(auto byte : input)
                fed.push_back(byte);
        }

        bool complete(Event event)
        {
            if(handler != nullptr)
            {
                handler->code = event;
                handler->handled = true;
            }

            return true;
        }

        npos::driver::Interrupt* handler = nullptr;
    };
}
