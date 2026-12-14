#pragma once

/**
 * @file Watchdog.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <iostream>

#include <libnpos/driver/hal/Watchdog.hpp>

namespace npos::driver::emulator
{
    class Watchdog : public npos::driver::hal::Watchdog
    {
    public:
        explicit Watchdog(bool verbose = false) : verbose(verbose) {}

        bool init() override
        {
            initialized = true;

            if(verbose)
                std::cout << "Emulator: Watchdog init" << std::endl;

            return true;
        }

        void refresh() override { refreshCount++; }

        bool verbose;
        bool initialized = false;
        int refreshCount = 0;
    };
}
