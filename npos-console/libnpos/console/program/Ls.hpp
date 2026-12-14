#pragma once

/**
 * @file Ls.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <etl/string.h>

#include <libnpos/console/Program.hpp>
#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::console::program
{
    class Ls : public Program
    {
    public:
        explicit Ls(Api& api);

        void start(Host& terminal, etl::string_view args) override;
        void resume() override;
        void handleResponse(kernel::ipc::Message& message) override;

    private:
        enum class State { IDLE, OPENING, READING, PRINTING, CLOSING };

        void onOpen(sys::fs::msg::dir::Open& response);
        void onRead(sys::fs::msg::dir::Read& response);
        void onClose();
        void print();
        void readNext();
        void close();
        void report(sys::fs::msg::Status status);

        Host* host = nullptr;
        State state = State::IDLE;
        etl::string<utils::text::MAX_PATH> path;
        kernel::ipc::Oid dir = kernel::ipc::NULL_OID;
        sys::fs::Info entry;
        etl::string<sys::fs::Info::NAME_SIZE + 16> line;
        size_t offset = 0;
        int exitCode = 0;
    };
}
