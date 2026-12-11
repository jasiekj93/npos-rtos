#pragma once

/**
 * @file SystemTick.hpp
 * @author Adrian Szczepanski
 * @date 02-10-2026
 */

#include <libnpos/sys/dev/Tick.hpp>

namespace npos::driver::hal
{
    class SystemTick
    {
    public:
        virtual ~SystemTick() = default;

        virtual sys::dev::Tick getTick() const = 0;
    };
}