/**
 * @file Date.cpp
 * @author Adrian Szczepanski
 * @date 19-10-2026
 */

#include "Date.hpp"

using namespace npos;
using namespace npos::console::program;

Date::Date(Api& api, etl::string_view clockName)
    : Program(api, "date", "date [-s YYYY-MM-DD [HH:MM[:SS]]] - show or set the date and time")
    , clockName(clockName)
{
}

void Date::start(Host& terminal, etl::string_view args)
{
    host = &terminal;
    setting = false;

    auto rest = utils::text::trim(args);

    if(not rest.empty())
    {
        utils::text::DateTime dateTime;
        auto option = utils::text::token(rest);

        if(not (option == "-s") or
            not utils::text::parseDateTime(rest, dateTime) or
            not utils::text::toTimestamp(dateTime, timestamp))
        {
            host->print("usage: date [-s YYYY-MM-DD [HH:MM[:SS]]]\r\n");
            return host->exit(*this, 1);
        }

        setting = true;
    }

    if(opened)
        return request();

    state = State::OPENING;
    sys::dev::api::open(*this, clockName);
    sys::dev::api::timerRegister(*this, sys::dev::msg::Timer::Mode::SINGLE_SHOT, OPEN_TIMEOUT);
    timers++;
}

void Date::handleResponse(kernel::ipc::Message& message)
{
    switch(message.type)
    {
    case sys::dev::msg::Type::OPEN:
        return onOpen(static_cast<sys::dev::msg::Open&>(message));
    case sys::dev::msg::Type::TIMER:
        return onTimer();
    case sys::dev::msg::Type::CLOCK:
        return onClock(static_cast<sys::dev::msg::Clock&>(message));
    default:
        return;
    }
}

void Date::onOpen(sys::dev::msg::Open& response)
{
    if(state != State::OPENING)
        return;

    if(response.getStatus() != sys::dev::msg::Open::Status::SUCCESS)
    {
        host->print("date: cannot open ");
        host->print(clockName);
        host->print("\r\n");
        return finish(1);
    }

    clock = response.getOpened();
    opened = true;
    request();
}

void Date::onTimer()
{
    if(timers > 0)
        timers--;

    if(timers == 0 and state == State::OPENING)
    {
        host->print("date: ");
        host->print(clockName);
        host->print(": no such device\r\n");
        finish(1);
    }
}

void Date::onClock(sys::dev::msg::Clock& response)
{
    if(state != State::WORKING)
        return;

    if(response.getStatus() != sys::dev::msg::Clock::Status::SUCCESS)
    {
        host->print("date: ");
        host->print(describe(response.getStatus()));
        host->print("\r\n");
        return finish(1);
    }

    etl::string<32> text;
    utils::text::formatDateTime(text, utils::text::toDateTime(response.getOutputTimestamp()));
    text.append("\r\n");
    host->print(etl::string_view(text.data(), text.size()));
    finish(0);
}

void Date::request()
{
    state = State::WORKING;

    if(setting)
        sys::dev::api::setTime(*this, clock, timestamp);
    else
        sys::dev::api::getTime(*this, clock);
}

void Date::finish(int code)
{
    state = State::IDLE;
    host->exit(*this, code);
}

const char* Date::describe(sys::dev::msg::Clock::Status status)
{
    switch(status)
    {
    case sys::dev::msg::Clock::Status::DEVICE_FAILURE: return "clock failure";
    case sys::dev::msg::Clock::Status::INVALID_TIMESTAMP: return "date out of the supported range";
    case sys::dev::msg::Clock::Status::NOT_INITIALIZED: return "clock not initialized";
    default: return "unknown error";
    }
}
