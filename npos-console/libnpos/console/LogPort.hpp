#pragma once

/**
 * @file LogPort.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <etl/string.h>

#include <libnpos/kernel/Tick.hpp>
#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/console/Terminal.hpp>

namespace npos::console
{
    /**
     * @brief Receives the syslog messages and prints them in a Terminal. It sets itself as the recipient of the logs
     * (sys::log::recipient) when it starts. The sender is shown by the name it registered in the Lookup, or by its
     * port when it has none, or when there is no Lookup.
     *
     * It does not write to the device, the Terminal keeps the text until its Port sends it. The Terminal is busy
     * while the Port runs a program or writes to the device, so the log waits for it (and so does the sender of the log,
     * it waits for the response): nothing that runs in the fiber of the Port may use the syslog, it would wait for itself.
     *
     * Priorities: higher than the Lookup would starve it, so the Lookup has the highest one. This port has to have a
     * LOWER priority than the console Port and the drivers: it waits for the terminal with sleep(), and a fiber of
     * a higher priority that is ready always wins, so the Port could never leave the terminal. The logs sent before
     * this port starts (it sets sys::log::recipient then) are lost.
     */
    class LogPort : public kernel::ipc::Port
    {
    public:
        // How long to wait before the next try, when the terminal is busy.
        static constexpr kernel::Tick RETRY_TICKS = 1;

        //Priority should be loweer than drivers and console::Port
        LogPort(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt&, Terminal&, Priority priority = 0);

        void process() override;

        // Prints one log. process() uses it, it is public so it can be tested without a scheduler
        // (a busy terminal makes it wait, and only a scheduler can do that).
        void handle(kernel::ipc::Message& message);

    protected:
        using Source = etl::string<sys::MAX_PATH_LENGTH + 1>;

        // The name from the Lookup, the port otherwise.
        static void findSource(kernel::ipc::PortId sender, Source& source);

    private:
        Terminal& terminal;
    };

    template<size_t STACK, size_t MESSAGE_QUEUE>
    class LogPortStatic : public LogPort
    {
    public:
        LogPortStatic(Terminal& terminal, Priority priority = 0)
            : LogPort("log", etl::span<uint32_t>(stackStorage, STACK), queueStorage, terminal, priority)
        {
        }

    private:
        alignas(16) uint32_t stackStorage[STACK];
        kernel::ipc::Port::MessageQueue<MESSAGE_QUEUE> queueStorage;
    };
}
