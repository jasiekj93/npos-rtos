#pragma once

/**
 * @file Text.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <cstdint>

#include <etl/string.h>
#include <etl/string_view.h>

#include <libnpos/sys/fs/Status.hpp>
#include <libnpos/sys/dev/Status.hpp>
#include <libnpos/kernel/ipc/Oid.hpp>
#include <libnpos/sys/log/Log.hpp>

namespace npos::console::utils::text
{
    etl::string_view trim(etl::string_view text);

    // Cuts the first space separated word off `rest` and returns it.
    etl::string_view token(etl::string_view& rest);

    // Applies `path` to the absolute path in `out`, handling ".", ".." and repeated slashes.
    bool apply(etl::istring& out, etl::string_view path);

    // Makes an absolute, normalized path from `path` relative to `directory`; false when longer than MAX_PATH.
    bool resolve(etl::string_view directory, etl::string_view path, etl::istring& out);

    void appendNumber(etl::istring& out, uint32_t value, size_t width = 0, char fill = ' ');
    void appendHex(etl::istring& out, uint8_t value);

    // Whole text must be decimal digits and fit in 32 bits.
    bool parseNumber(etl::string_view text, uint32_t& value);

    // Calendar fields of a UTC timestamp (seconds since 1970-01-01).
    struct DateTime
    {
        uint16_t year;
        uint8_t month;
        uint8_t day;
        uint8_t hour;
        uint8_t minute;
        uint8_t second;
    };

    bool isLeapYear(uint32_t year);
    uint32_t daysInMonth(uint32_t year, uint32_t month);

    // Timestamps start in 1970.
    bool isValid(const DateTime& dateTime);

    // Civil from days, after Howard Hinnant.
    DateTime toDateTime(uint64_t timestamp);

    // False when the fields are not a valid date.
    bool toTimestamp(const DateTime& dateTime, uint64_t& timestamp);

    // YYYY-MM-DD HH:MM:SS
    void formatDateTime(etl::istring& out, const DateTime& dateTime);

    // YYYY-MM-DD with an optional HH:MM[:SS] after a space or 'T'.
    bool parseDateTime(etl::string_view text, DateTime& result);

    const char* describe(sys::fs::Status status);
    const char* describe(sys::dev::Status status);
    etl::string_view syslogLevel(sys::log::Level level);
    etl::string<10> printOid(kernel::ipc::Oid oid);

    // "{3}", how a log sender without a registered name is shown.
    etl::string<7> printPort(kernel::ipc::PortId port);
}
