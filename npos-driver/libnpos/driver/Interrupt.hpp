#pragma once

/**
 * @file Interrupt.hpp
 * @author Adrian Szczepanski
 * @date 16-09-2026
 */

#include <cstdint>

namespace npos::driver
{
    struct Interrupt
    {
        using Code = uint8_t;
        using Value = uint32_t;

        Code code = 0;
        Value value = 0;
        volatile bool handled = false;
    };

    class Interruptable
    {
    public:
        virtual ~Interruptable() = default;

        virtual void setInterruptHandler(Interrupt*) = 0;
        virtual void clearInterruptHandler() = 0;
    };
}