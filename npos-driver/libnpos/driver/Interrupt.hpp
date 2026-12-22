#pragma once

/**
 * @file Interrupt.hpp
 * @author Adrian Szczepanski
 * @date 16-09-2026
 */

#include <cstdint>

namespace npos::driver
{
    using Channel = uint8_t;

    struct Interrupt
    {
        using Code = uint8_t;
        using Value = uint32_t;

        volatile Code code = 0;
        volatile Value value = 0;
        volatile bool handled = false;
    };

    class Interruptable
    {
    public:
        virtual ~Interruptable() = default;

        virtual void setInterruptHandler(Interrupt*, Channel = 0) = 0;
        virtual void clearInterruptHandler(Channel = 0) = 0;
    };
}