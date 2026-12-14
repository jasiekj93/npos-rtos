#pragma once

/**
 * @file Echo.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <etl/span.h>
#include <etl/string.h>

#include <libnpos/console/Program.hpp>
#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::console::program
{
    // echo <text> prints the text, echo <text> > <file> or >> <file> writes it to a file.
    class Echo : public Program
    {
    public:
        explicit Echo(Api& api);

        void start(Host& terminal, etl::string_view args) override;
        void handleResponse(kernel::ipc::Message& message) override;

    private:
        enum class State { IDLE, OPENING, WRITING, CLOSING };

        void onOpen(sys::fs::msg::file::Open& response);
        void onWrite(sys::fs::msg::file::Write& response);
        void onClose();
        void report(sys::fs::msg::Status status);

        Host* host = nullptr;
        State state = State::IDLE;
        etl::string<utils::text::MAX_PATH> path;
        etl::string<96> data;
        kernel::ipc::Oid file = kernel::ipc::NULL_OID;
        int exitCode = 0;
    };
}
