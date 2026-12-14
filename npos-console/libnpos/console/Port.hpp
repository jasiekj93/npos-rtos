#pragma once

/**
 * @file Port.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/console/Terminal.hpp>

namespace npos::console
{
    class Port : public kernel::ipc::Port, public Terminal::Output
    {
    public:
        static constexpr unsigned MAX_READ_ERRORS = 3;
        static constexpr size_t INPUT_BUFFER_SIZE = 128;
        static constexpr size_t OUTPUT_BUFFER_SIZE = 256;

        Port(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt&, 
            etl::string_view deviceName, Priority priority = 0);

        void process() override;

        inline auto& getTerminal() { return terminal; }

        // Terminal::Output
        void write(etl::span<const uint8_t> data) override;

    private:
        etl::string_view deviceName;
        unsigned readErrors = 0;
        Terminal terminal;
        Device dev;
    };

    template<size_t STACK, size_t MESSAGE_QUEUE, size_t
    class PortStatic
}