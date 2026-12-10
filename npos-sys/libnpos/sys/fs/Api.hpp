#pragma once

/**
 * @file Api.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/string.h>

#include <libnpos/sys/fs/Flags.hpp>

namespace npos::sys::fs
{
    namespace file
    {
        void open(etl::string_view name, Flags);
    }
}