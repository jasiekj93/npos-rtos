#pragma once

/**
 * @file Mv.hpp
 * @author Adrian Szczepanski
 * @date 15-12-2026
 */

#include <libnpos/mdlwr/Program.hpp>

namespace npos::mdlwr::program
{
    /**
     * @brief mv [-f] <source> <target>, for files and directories. The target is the exact new path. A target that
     * exists is an error, unless -f: then it is removed (only when it is of the same type as the source) and the move
     * is repeated.
     */
    class Mv : public Program
    {
    public:
        Mv();

        int start(etl::string_view args) override;
    };
}
