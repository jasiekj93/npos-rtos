#pragma once

/**
 * @file Hexdump.hpp
 * @author Adrian Szczepanski
 * @date 23-10-2026
 */

#include <etl/span.h>
#include <etl/string.h>

#include <libnpos/console/Program.hpp>
#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::console::program
{
    class Hexdump : public Program
    {
    public:
        explicit Hexdump(Api& api);

        void start(Host& terminal, etl::string_view args) override;
        void resume() override;
        void handleResponse(kernel::ipc::Message& message) override;

    private:
        static constexpr size_t BYTES_PER_LINE = 16;

        enum class State { IDLE, OPENING, READING, CLOSING };

        void onOpen(sys::fs::msg::file::Open& response);
        void onRead(sys::fs::msg::file::Read& response);
        void onClose();
        void appendHex(uint32_t value, int digits);
        void appendOffset(size_t offset);
        void format();
        void print();
        void readNext();
        void close();
        void report(sys::fs::msg::Status status);

        Host* host = nullptr;
        State state = State::IDLE;
        etl::string<utils::text::MAX_PATH> path;
        kernel::ipc::Oid file = kernel::ipc::NULL_OID;
        uint8_t buffer[BYTES_PER_LINE];
        etl::string<96> line;
        size_t fileOffset = 0;
        size_t length = 0;
        size_t printed = 0;
        bool waiting = false;
        bool finishing = false;
        int exitCode = 0;
    };
}
