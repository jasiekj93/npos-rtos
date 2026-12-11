#pragma once

/**
 * @file Info.hpp
 * @author Adrian Szczepanski
 * @date 06-11-2026
 */

#include <cstdint>

#include <libnpos/sys/Path.hpp>

namespace npos::sys::fs
{
    struct Info
    {
        enum Type : uint8_t
        {
            FILE,
            DIRECTORY
        };

        Type type = FILE;
        uint32_t size = 0;
        Path path;
    };
}