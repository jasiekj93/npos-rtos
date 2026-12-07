#pragma once

/**
 * @file Tick.hpp
 * @author Adrian Szczepanski
 * @date 07-12-2026
 */

#include <cstdint>

namespace npos::kernel
{
    using Tick = uint32_t;


    class TickSource
    {
    public:
        virtual ~TickSource() = default;

        virtual Tick getTick() = 0;
    };
}

