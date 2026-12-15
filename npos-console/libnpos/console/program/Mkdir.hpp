#pragma once

/**
 * @file Mkdir.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    class Mkdir : public Program
    {
    public:
        Mkdir();

        int start(etl::string_view args) override;
    };
}
