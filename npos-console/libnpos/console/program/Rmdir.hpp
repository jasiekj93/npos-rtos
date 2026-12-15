#pragma once

/**
 * @file Rmdir.hpp
 * @author Adrian Szczepanski
 * @date 30-10-2026
 */

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    class Rmdir : public Program
    {
    public:
        Rmdir();

        int start(etl::string_view args) override;
    };
}
