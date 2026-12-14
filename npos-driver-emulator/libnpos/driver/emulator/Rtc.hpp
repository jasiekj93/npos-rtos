#pragma once

/**
 * @file Rtc.hpp
 * @author Adrian Szczepanski
 * @date 01-10-2026
 */

#include <libnpos/driver/hal/Rtc.hpp>

namespace npos::driver::emulator
{
    class Rtc : public npos::driver::hal::Rtc
    {
    public:
        bool initialize() override
        {
            return true;
        }

        bool setTime(const Time& time) override
        {
            this->time = time;
            return true;
        }

        bool getTime(Time& time) override
        {
            time = this->time;
            return true;
        }

        bool setDate(const Date& date) override
        {
            this->date = date;
            return true;
        }

        bool getDate(Date& date) override
        {
            date = this->date;
            return true;
        }

        Time time { 12, 50, 24 };
        Date date { 29, 9, 26 };
    };
}