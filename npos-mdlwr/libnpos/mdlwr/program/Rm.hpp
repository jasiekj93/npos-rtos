#pragma once

/**
 * @file Rm.hpp
 * @author Adrian Szczepanski
 * @date 15-12-2026
 */

#include <libnpos/mdlwr/Program.hpp>

namespace npos::mdlwr::program
{
    /**
     * @brief rm [-r] [-f] <path>... removes files, and directories with -r. -f ignores the paths that do not exist.
     * The root "/" is never removed. The exit code is 1 when any path failed, the others are removed anyway.
     */
    class Rm : public Program
    {
    public:
        Rm();

        int start(etl::string_view args) override;
    };
}
