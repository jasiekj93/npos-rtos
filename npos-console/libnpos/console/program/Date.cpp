/**
 * @file Date.cpp
 * @author Adrian Szczepanski
 * @date 19-10-2026
 */

#include "Date.hpp"

#include <etl/string.h>

#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/dev/Api.hpp>

using namespace npos;
using namespace npos::console::program;

Date::Date(etl::string_view clockName)
    : Program("date", "date [-s YYYY-MM-DD [HH:MM[:SS]]] - show or set the date and time")
    , clockName(clockName)
{
}

int Date::start(etl::string_view args)
{
    if(not host)
        return 1;

    bool setting = false;
    sys::dev::Timestamp timestamp = 0;
    auto rest = utils::text::trim(args);

    if(not rest.empty())
    {
        utils::text::DateTime dateTime;
        auto option = utils::text::token(rest);

        if(not (option == "-s") or
            not utils::text::parseDateTime(rest, dateTime) or
            not utils::text::toTimestamp(dateTime, timestamp))
        {
            return usage("date [-s YYYY-MM-DD [HH:MM[:SS]]]");
        }

        setting = true;
    }

    sys::dev::Device clock;
    auto status = sys::dev::open(clock, clockName);

    if(status != sys::dev::Status::SUCCESS)
    {
        host->print("date: ");
        host->print(clockName);
        host->print(": ");
        host->print(utils::text::describe(status));
        host->print("\r\n");
        return 1;
    }

    if(setting)
        status = sys::dev::clock::setTime(clock, timestamp);
    else
        status = sys::dev::clock::getTime(clock, timestamp);

    int exitCode = 0;

    if(status == sys::dev::Status::SUCCESS)
    {
        etl::string<32> text;
        utils::text::formatDateTime(text, utils::text::toDateTime(timestamp));
        text.append("\r\n");
        host->print(etl::string_view(text.c_str(), text.size()));
    }
    else
    {
        host->print("date: ");
        host->print(status == sys::dev::Status::INVALID_PARAMETER ? "date out of the supported range" : utils::text::describe(status));
        host->print("\r\n");
        exitCode = 1;
    }

    sys::dev::close(clock);
    return exitCode;
}
