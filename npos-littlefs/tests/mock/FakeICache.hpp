#pragma once

/**
 * @file FakeICache.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <libnpos/littlefs/hal/ICache.hpp>

namespace mock
{
    class FakeICache : public npos::littlefs::hal::ICache
    {
    public:
        bool init() override { ++initCount; return true; }
        bool enable() override { ++enableCount; return true; }
        bool disable() override { ++disableCount; return true; }

        int initCount = 0;
        int enableCount = 0;
        int disableCount = 0;
    };
}
