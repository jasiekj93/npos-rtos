#pragma once

/**
 * @file Rm.hpp
 * @author Adrian Szczepanski
 * @date 30-10-2026
 */

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    class Rm : public Program
    {
    public:
        Rm();

        int start(etl::string_view args) override;
    };
}
