#pragma once

/**
 * @file Random.hpp
 * @author Adrian Szczepanski
 * @date 19-10-2026
 */

#include <etl/random.h>

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    // random <size> prints random bytes as hex, random <size> > <file> or >> <file> writes them to a file.
    class Random : public Program
    {
    public:
        static constexpr uint32_t DEFAULT_SEED = 0x6e706f73;
        static constexpr size_t BYTES_PER_LINE = 32;

        // The generator keeps its state between runs, so every run gives other bytes.
        explicit Random(uint32_t seed = DEFAULT_SEED);

        int start(etl::string_view args) override;

    private:
        uint8_t nextByte();
        int print(uint32_t size);
        int write(etl::string_view path, uint32_t size, bool append);

        etl::random_xorshift generator;
        uint32_t word = 0;
        uint8_t bytesLeft = 0;
    };
}
