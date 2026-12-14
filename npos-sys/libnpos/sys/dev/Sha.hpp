#pragma once

/**
 * @file Sha.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <etl/array.h>

namespace npos::sys::dev
{
    using Sha256 = etl::array<uint8_t, 32>;
}