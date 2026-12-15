#pragma once

/**
 * @file Cd.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    // The directory is opened first so a nonexistent path never becomes the working directory.
    class Cd : public Program
    {
    public:
        Cd();

        int start(etl::string_view args) override;
    };
}
