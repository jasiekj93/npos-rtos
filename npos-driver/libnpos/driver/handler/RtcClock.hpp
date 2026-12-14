#pragma once

/**
 * @file RtcClock.hpp
 * @author Adrian Szczepanski
 * @date 29-09-2026
 */

#include <etl/optional.h>
#include <etl/utility.h>

#include <libnpos/sys/dev/msg/Clock.hpp>
#include <libnpos/driver/Handler.hpp>
#include <libnpos/driver/hal/Rtc.hpp>

namespace npos::driver::handler
{
    class RtcClock : public Handler
    {
    public:
        static constexpr sys::dev::Timestamp MAX_TIMESTAMP = 4102444799;
        static constexpr sys::dev::Timestamp MIN_TIMESTAMP = 946684800;

        using DateTime = etl::pair<hal::Rtc::Time, hal::Rtc::Date>;

        static sys::dev::Timestamp fromRtcTime(const hal::Rtc::Time& time, const hal::Rtc::Date& date);
        static etl::optional<DateTime> toRtcTime(sys::dev::Timestamp timestamp);

        RtcClock(etl::string_view name, hal::Rtc& rtc);

        bool accepts(kernel::ipc::Message::Type) const override;

    protected:
        void process(kernel::ipc::Message&) override;
        bool initialize() override;
        void deinitialize() override;

        void getTime(sys::dev::msg::Clock& request);
        void setTime(sys::dev::msg::Clock& request);

    private:
        hal::Rtc& rtc;
    };
}
