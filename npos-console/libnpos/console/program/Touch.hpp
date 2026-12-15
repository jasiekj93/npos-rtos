#pragma once

/**
 * @file Touch.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    // Creates the file when it does not exist, the content of an existing one is not changed.
    class Touch : public Program
    {
    public:
        Touch();

        int start(etl::string_view args) override;
    };
}
