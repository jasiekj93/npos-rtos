#pragma once

/**
 * @file LogStream.hpp
 * @author Adrian Szczepanski
 * @date 14-10-2026
 */

#include <etl/span.h>
#include <etl/string.h>
#include <etl/string_stream.h>
#include <etl/vector.h>

#include <libnpos/sys/log/Log.hpp>

namespace npos::sys::log
{
    class LogStream
    {
    public:
        static constexpr size_t MAX_NUMBER_LENGTH = 20; 
        static constexpr size_t MAX_MESSAGE_LENGTH = 128; 

        explicit LogStream(Level level);

        LogStream& operator<<(etl::string_view str);
        LogStream& operator<<(const char* str);
        LogStream& operator<<(const etl::ivector<uint8_t>& vector);
        LogStream& operator<<(const etl::span<const uint8_t>& span);
        LogStream& operator<<(bool value);
        LogStream& operator<<(int value);
        LogStream& operator<<(uint8_t value);
        LogStream& operator<<(unsigned int value);
        LogStream& operator<<(unsigned long value);
        LogStream& operator<<(const etl::format_spec& format);
        // Sends the collected text to the log recipient and starts a new message.
        LogStream& operator<<(const Endl&);

    private:
        Level level;
        etl::string<MAX_MESSAGE_LENGTH> buffer;
        etl::string<MAX_NUMBER_LENGTH> numberBuffer;
        etl::string_stream stream;
        bool overflowFlag;
    };
}
