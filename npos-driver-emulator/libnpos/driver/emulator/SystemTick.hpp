#pragma once

/**
 * @file SystemTick.hpp
 * @author Adrian Szczepanski
 * @date 12-10-2026
 */

#include <chrono>

#include <libnpos/driver/hal/SystemTick.hpp>

namespace npos::driver::emulator
{
    class SystemTick : public npos::driver::hal::SystemTick
    {
    public:
        npos::sys::dev::Tick getTick() const override
        {
            return static_cast<npos::sys::dev::Tick>(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()
                ).count()
            );
        }
    };
}