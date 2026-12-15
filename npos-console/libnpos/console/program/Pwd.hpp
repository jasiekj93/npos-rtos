#pragma once

/**
 * @file Pwd.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    class Pwd : public Program
    {
    public:
        Pwd();

        int start(etl::string_view args) override;
    };
}
