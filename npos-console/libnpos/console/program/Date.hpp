#pragma once

/**
 * @file Date.hpp
 * @author Adrian Szczepanski
 * @date 19-10-2026
 */

#include <etl/string.h>

#include <libnpos/console/Program.hpp>
#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/dev/Api.hpp>

namespace npos::console::program
{
    // date prints the time of the clock device, date -s <YYYY-MM-DD [HH:MM[:SS]]> sets it.
    class Date : public Program
    {
    public:
        // Nobody answers an open of a device that does not exist, so the program gives up after this time.
        static constexpr sys::dev::Tick OPEN_TIMEOUT = 1000;

        Date(Api& api, etl::string_view clockName);

        void start(Host& terminal, etl::string_view args) override;
        void handleResponse(kernel::ipc::Message& message) override;

    private:
        enum class State { IDLE, OPENING, WORKING };

        void onOpen(sys::dev::msg::Open& response);
        // Every run leaves one timer behind, only the last answer belongs to the run that waits.
        void onTimer();
        void onClock(sys::dev::msg::Clock& response);
        void request();
        void finish(int code);

        static const char* describe(sys::dev::msg::Clock::Status status);

        etl::string_view clockName;
        Host* host = nullptr;
        State state = State::IDLE;
        kernel::ipc::Oid clock = kernel::ipc::NULL_OID;
        bool opened = false;
        bool setting = false;
        uint64_t timestamp = 0;
        size_t timers = 0;
    };
}
