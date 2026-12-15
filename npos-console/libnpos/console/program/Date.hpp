#pragma once

/**
 * @file Date.hpp
 * @author Adrian Szczepanski
 * @date 19-10-2026
 */

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    // date prints the time of the clock device, date -s <YYYY-MM-DD [HH:MM[:SS]]> sets it.
    // The device is opened for the time of the command only, so other ports can use it between the commands.
    class Date : public Program
    {
    public:
        // The view has to outlive the program.
        explicit Date(etl::string_view clockName);

        int start(etl::string_view args) override;

    private:
        etl::string_view clockName;
    };
}
