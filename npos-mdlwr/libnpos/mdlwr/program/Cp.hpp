#pragma once

/**
 * @file Cp.hpp
 * @author Adrian Szczepanski
 * @date 15-12-2026
 */

#include <libnpos/mdlwr/Program.hpp>

namespace npos::mdlwr::program
{
    /**
     * @brief cp [-r] [-f] <source> <target>. A directory needs -r. The target is the exact path of the copy (not a
     * directory to copy into). A target that exists is an error, unless -f: then it is removed (only when it is of the
     * same type as the source) and the copy is repeated.
     */
    class Cp : public Program
    {
    public:
        Cp();

        int start(etl::string_view args) override;
    };
}
