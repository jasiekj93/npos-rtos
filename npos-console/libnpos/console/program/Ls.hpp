#pragma once

/**
 * @file Ls.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    class Ls : public Program
    {
    public:
        Ls();

        int start(etl::string_view args) override;
    };
}
