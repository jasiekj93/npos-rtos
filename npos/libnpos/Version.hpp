#pragma once

/**
 * @file Version.hpp
 * @author Adrian Szczepanski
 * @date 19-10-2026
 */

#include <etl/string.h>
#include <etl/to_string.h>

namespace npos
{
    struct Version
    {
        using Value = uint32_t;
        using Major = uint8_t;
        using Minor = uint8_t;
        using Patch = uint8_t;

        union 
        {
            struct
            {
                Major major;
                Minor minor;
                Patch patch;
            };

            Value value;
        };

        inline void toString(etl::istring& out, bool append) const
        {
            etl::to_string(static_cast<unsigned>(major), out, append);
            out.push_back('.');
            etl::to_string(static_cast<unsigned>(minor), out, true);
            out.push_back('.');
            etl::to_string(static_cast<unsigned>(patch), out, true);
        }
    };

    constexpr Version::Major VERSION_MAJOR = 0;
    constexpr Version::Minor VERSION_MINOR = 1;
    constexpr Version::Patch VERSION_PATCH = 0;

    constexpr Version VERSION = { VERSION_MAJOR, VERSION_MINOR, VERSION_PATCH };

}