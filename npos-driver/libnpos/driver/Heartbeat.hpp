#pragma once

/**
 * @file Heartbeat.hpp
 * @author Adrian Szczepanski
 * @date 19-10-2026
 */

#include <etl/string_view.h>

#include <libnpos/kernel/nps/Fiber.hpp>
#include <libnpos/sys/dev/Api.hpp>

namespace npos::driver
{
    // Opens the led device and toggles one of its leds every interval ticks.
    class Heartbeat : public kernel::nps::Fiber
    {
    public:
        Heartbeat(etl::string_view name, etl::span<uint32_t> stack, etl::string_view ledName, 
            unsigned ledId, kernel::Tick interval, Priority priority = 0);

        void process();

    private:
        etl::string_view ledName;
        unsigned ledId;
        kernel::Tick interval;
    };
}
