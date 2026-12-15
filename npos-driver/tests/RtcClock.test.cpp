#include <libnpos/driver/handler/RtcClock.hpp>

#include "Fakes.hpp"

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::driver;
using namespace npos::sys::dev;

namespace
{
    constexpr kernel::ipc::PortId OWNER = 4;

    hal::Rtc::Time timeOf(uint8_t hours, uint8_t minutes, uint8_t seconds)
    {
        return {hours, minutes, seconds};
    }

    hal::Rtc::Date dateOf(uint8_t day, uint8_t month, uint8_t year)
    {
        return {day, month, year};
    }
}

TEST_GROUP(RtcTime)
{
};

TEST(RtcTime, ConvertsTheRtcTimeToTheUnixTimestamp)
{
    CHECK_EQUAL(946684800, handler::RtcClock::fromRtcTime(timeOf(0, 0, 0), dateOf(1, 1, 0)));
    CHECK_EQUAL(1709210096, handler::RtcClock::fromRtcTime(timeOf(12, 34, 56), dateOf(29, 2, 24)));
    CHECK_EQUAL(1735689600, handler::RtcClock::fromRtcTime(timeOf(0, 0, 0), dateOf(1, 1, 25)));
    CHECK_EQUAL(4102444799, handler::RtcClock::fromRtcTime(timeOf(23, 59, 59), dateOf(31, 12, 99)));
}

TEST(RtcTime, ConvertsTheTimestampToTheRtcTime)
{
    auto result = handler::RtcClock::toRtcTime(1709210096);

    CHECK(result.has_value());
    CHECK_EQUAL(12, result->first.hours);
    CHECK_EQUAL(34, result->first.minutes);
    CHECK_EQUAL(56, result->first.seconds);
    CHECK_EQUAL(29, result->second.day);
    CHECK_EQUAL(2, result->second.month);
    CHECK_EQUAL(24, result->second.year);
}

TEST(RtcTime, KeepsTheLimitsOfTheRtc)
{
    auto first = handler::RtcClock::toRtcTime(handler::RtcClock::MIN_TIMESTAMP);
    auto last = handler::RtcClock::toRtcTime(handler::RtcClock::MAX_TIMESTAMP);

    CHECK(first.has_value());
    CHECK_EQUAL(0, first->second.year);
    CHECK_EQUAL(1, first->second.month);
    CHECK_EQUAL(1, first->second.day);

    CHECK(last.has_value());
    CHECK_EQUAL(99, last->second.year);
    CHECK_EQUAL(12, last->second.month);
    CHECK_EQUAL(31, last->second.day);
    CHECK_EQUAL(23, last->first.hours);

    CHECK(not handler::RtcClock::toRtcTime(handler::RtcClock::MIN_TIMESTAMP - 1).has_value());
    CHECK(not handler::RtcClock::toRtcTime(handler::RtcClock::MAX_TIMESTAMP + 1).has_value());
}

TEST(RtcTime, ConversionsAreInverseThroughAYearWithTheLeapDay)
{
    for(Timestamp t = 1709164800; t < 1709164800 + 366 * 86400; t += 86400 + 3671)
    {
        auto parts = handler::RtcClock::toRtcTime(t);

        CHECK(parts.has_value());
        CHECK_EQUAL(t, handler::RtcClock::fromRtcTime(parts->first, parts->second));
    }
}

TEST_GROUP(RtcClockHandler)
{
    fake::Rtc rtc;
    handler::RtcClock handler{"/dev/rtc", rtc};
    kernel::ipc::Oid device{2, 3};

    void setup() override
    {
        handler.setOid(device);

        msg::Open open(device);
        open.sender = OWNER;
        handler.onOpen(open);
    }

    msg::Clock send(msg::Clock::Operation operation, Timestamp timestamp = 0)
    {
        msg::Clock message(device, operation, timestamp);
        message.sender = OWNER;
        handler.onRequest(message);
        return message;
    }
};

TEST(RtcClockHandler, InitializesTheRtcOnOpen)
{
    CHECK_EQUAL(1, rtc.initCount);
}

TEST(RtcClockHandler, GetsTheTimeOfTheRtc)
{
    rtc.time = timeOf(12, 34, 56);
    rtc.date = dateOf(29, 2, 24);

    auto message = send(msg::Clock::GET_TIME);

    CHECK_EQUAL(Status::SUCCESS, message.getStatus());
    CHECK_EQUAL(1709210096, message.getOutputTimestamp());
}

TEST(RtcClockHandler, ReportsARtcThatCannotBeRead)
{
    rtc.getOk = false;

    CHECK_EQUAL(Status::DEVICE_ERROR, send(msg::Clock::GET_TIME).getStatus());
}

TEST(RtcClockHandler, SetsTheTimeAndTheDateOfTheRtc)
{
    auto message = send(msg::Clock::SET_TIME, 1709210096);

    CHECK_EQUAL(Status::SUCCESS, message.getStatus());
    CHECK_EQUAL(1709210096, message.getOutputTimestamp());
    CHECK_EQUAL(12, rtc.time.hours);
    CHECK_EQUAL(34, rtc.time.minutes);
    CHECK_EQUAL(56, rtc.time.seconds);
    CHECK_EQUAL(29, rtc.date.day);
    CHECK_EQUAL(2, rtc.date.month);
    CHECK_EQUAL(24, rtc.date.year);
}

TEST(RtcClockHandler, RefusesATimeOutsideTheRtcRange)
{
    CHECK_EQUAL(Status::INVALID_PARAMETER, send(msg::Clock::SET_TIME, 5).getStatus());
    CHECK_EQUAL(Status::INVALID_PARAMETER, send(msg::Clock::SET_TIME, handler::RtcClock::MAX_TIMESTAMP + 1).getStatus());
}

TEST(RtcClockHandler, ReportsARtcThatCannotBeSet)
{
    rtc.setOk = false;

    CHECK_EQUAL(Status::DEVICE_ERROR, send(msg::Clock::SET_TIME, 1709210096).getStatus());
}

TEST(RtcClockHandler, RefusesAnUnknownOperation)
{
    CHECK_EQUAL(Status::INVALID_OPERATION, send(static_cast<msg::Clock::Operation>(4)).getStatus());
}
