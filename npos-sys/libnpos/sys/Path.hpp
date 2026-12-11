#pragma once

/**
 * @file Path.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/string.h>

namespace npos::sys
{
    static constexpr size_t MAX_PATH_LENGTH = 64;

    using Path = etl::string<MAX_PATH_LENGTH>;
    using PathView = etl::string_view;
}