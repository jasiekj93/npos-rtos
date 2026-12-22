#pragma once

/**
 * @file Port.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/sys/dev/Api.hpp>
#include <libnpos/console/Terminal.hpp>

namespace npos::console
{
    /**
     * @brief Connects a Terminal with a transceiver device (e.g. an UART): reads the typed bytes and writes
     * what the terminal prints. It is the only writer of the device, the logs of the LogPort go out through it too.
     * The programs run in the fiber of this port.
     *
     * A device that waits for bytes in the read can't be written meanwhile, so the text put in the terminal by the
     * LogPort goes out after the next typed byte. A device that answers at once (UartIntBuffered) is polled
     * every tick, so the text goes out at once.
     */
    class Port : public kernel::ipc::Port, public Terminal::Output
    {
    public:
        // The port gives up after that many reads that failed in a row.
        static constexpr unsigned MAX_READ_ERRORS = 3;
        static constexpr size_t INPUT_BUFFER_SIZE = 128;

        Port(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt&, Terminal::ProgramStorageInt&,
            etl::string_view deviceName, Priority priority = 0);

        void process() override;

        inline auto& getTerminal() { return terminal; }

        // Printed once, when the device is opened, before the first prompt. The view has to outlive the port.
        inline void setGreetings(etl::string_view value) { greetings = value; }

        // Terminal::Output. A failed write is lost, there is nobody to tell.
        void write(etl::span<const uint8_t> data) override;

    protected:
        void print(etl::string_view);

    private:
        etl::string_view deviceName;
        etl::string_view greetings;
        unsigned readErrors = 0;
        Terminal terminal;
        sys::dev::Device dev = kernel::ipc::NULL_OID;
    };

    template<size_t STACK, size_t MESSAGE_QUEUE, size_t PROGRAMS>
    class PortStatic : public Port
    {
    public:
        PortStatic(etl::string_view name, etl::string_view deviceName, Priority priority = 0)
            : Port(name, etl::span<uint32_t>(stackStorage, STACK), queueStorage, programStorage, deviceName, priority)
        {
        }

    private:
        alignas(16) uint32_t stackStorage[STACK];
        kernel::ipc::Port::MessageQueue<MESSAGE_QUEUE> queueStorage;
        Terminal::ProgramStorage<PROGRAMS> programStorage;
    };
}
