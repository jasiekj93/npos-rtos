#pragma once

/**
 * @file Hexdump.hpp
 * @author Adrian Szczepanski
 * @date 23-10-2026
 */

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    class Hexdump : public Program
    {
    public:
        static constexpr size_t BYTES_PER_LINE = 16;

        Hexdump();

        int start(etl::string_view args) override;
    };
}
