#pragma once

/**
 * @file RecordingOutput.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <etl/span.h>
#include <etl/string.h>

#include <libnpos/console/Terminal.hpp>

namespace mock
{
    // Terminal::Output that remembers the text and how many times it was written.
    class RecordingOutput : public npos::console::Terminal::Output
    {
    public:
        void write(etl::span<const uint8_t> data) override
        {
            writes++;
            text.append(reinterpret_cast<const char*>(data.data()), data.size());
        }

        // The text written since the last call.
        etl::string<8192> take()
        {
            auto result = text;
            text.clear();
            return result;
        }

        etl::string<8192> text;
        size_t writes = 0;
    };
}
