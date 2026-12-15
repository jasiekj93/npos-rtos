#pragma once

/**
 * @file Echo.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    // echo <text> prints the text, echo <text> > <file> or >> <file> writes it to a file.
    class Echo : public Program
    {
    public:
        Echo();

        int start(etl::string_view args) override;
    };
}
