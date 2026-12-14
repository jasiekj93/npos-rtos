#pragma once

/**
 * @file Random.hpp
 * @author Adrian Szczepanski
 * @date 19-10-2026
 */

#include <etl/random.h>
#include <etl/span.h>
#include <etl/string.h>

#include <libnpos/console/Program.hpp>
#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::console::program
{
    // random <size> prints random bytes as hex, random <size> > <file> or >> <file> writes them to a file.
    class Random : public Program
    {
    public:
        static constexpr uint32_t DEFAULT_SEED = 0x6e706f73;
        static constexpr size_t BYTES_PER_LINE = 32;

        // The generator keeps its state between runs, so every run gives other bytes.
        explicit Random(Api& api, uint32_t seed = DEFAULT_SEED);

        void start(Host& terminal, etl::string_view args) override;
        void resume() override;
        void handleResponse(kernel::ipc::Message& message) override;

    private:
        enum class State { IDLE, PRINTING, OPENING, WRITING, CLOSING };

        uint8_t nextByte();
        // Prints the bytes as hex lines; a line the host did not take completely is sent again by resume().
        void printNext();
        void onOpen(sys::fs::msg::file::Open& response);
        void onWrite(sys::fs::msg::file::Write& response);
        void onClose();
        void writeNext();
        void close();
        void report(sys::fs::msg::Status status);

        etl::random_xorshift generator;
        uint32_t word = 0;
        uint8_t bytesLeft = 0;

        Host* host = nullptr;
        State state = State::IDLE;
        etl::string<utils::text::MAX_PATH> path;
        kernel::ipc::Oid file = kernel::ipc::NULL_OID;
        uint8_t buffer[64];
        etl::string<BYTES_PER_LINE * 2 + 2> line;
        size_t offset = 0;
        size_t chunk = 0;
        uint32_t remaining = 0;
        bool waiting = false;
        int exitCode = 0;
    };
}
