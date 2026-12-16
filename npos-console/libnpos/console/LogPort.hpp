#pragma once

/**
 * @file LogPort.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <etl/queue.h>
#include <etl/string.h>

#include <libnpos/kernel/Tick.hpp>
#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/console/Terminal.hpp>
#include <libnpos/sys/Path.hpp>
#include <libnpos/sys/log/Log.hpp>

namespace npos::console
{
    /**
     * @brief Receives the syslog messages and prints them in a Terminal. It sets itself as the recipient of the logs
     * (sys::log::recipient) when it starts. The sender is shown by the name it registered in the Lookup, or by its
     * port when it has none, or when there is no Lookup.
     *
     * A log is copied to the own buffer and the sender gets the response at once, it does not wait for the terminal.
     * The buffer is emptied into the Terminal (which keeps the text until its Port sends it to the device) when
     * the terminal is free: after every log, and then every RETRY_TICKS while something is left. Only a full buffer
     * makes the port wait for the terminal (the flush, which gives the console the time to leave it), and then
     * the sender waits for the response too. So nothing that runs in the fiber of the console Port may log without
     * limit: the logs would fill the buffer and the port would wait for the console that waits for the response.
     *
     * Priorities: higher than the Lookup would starve it, so the Lookup has the highest one. This port has to have a
     * LOWER priority than the console Port and the drivers: it waits for the terminal, and a fiber of a higher
     * priority that is ready always wins. The logs sent before this port starts (it sets sys::log::recipient then)
     * are lost.
     */
    class LogPort : public kernel::ipc::Port
    {
    public:
        static constexpr size_t MAX_MESSAGE_LENGTH = 128;

        // How long to wait before the next try to empty the buffer, when the terminal is busy.
        static constexpr kernel::Tick RETRY_TICKS = 1;

        using Source = etl::string<sys::MAX_PATH_LENGTH + 1>;

        struct Entry
        {
            sys::log::Level level;
            bool overflow;
            Source source;
            etl::string<MAX_MESSAGE_LENGTH> message;
        };

        using EntryQueueInt = etl::iqueue<Entry>;

        template<size_t N>
        using EntryQueue = etl::queue<Entry, N>;

        //Priority should be lower than drivers and console::Port
        LogPort(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt&, EntryQueueInt&, Terminal&, Priority priority = 0);

        void process() override;

        /**
         * @brief Takes one log to the buffer. When the buffer is full it is flushed first (it waits for the terminal).
         * process() uses it, it is public so it can be tested without a scheduler (as long as the terminal is free).
         */
        void handle(kernel::ipc::Message& message);

        // Moves the logs to the terminal as long as it is free. True when the buffer is empty.
        bool tryFlush();

        // Moves all the logs to the terminal, waiting for it when it is busy.
        void flush();

        inline size_t pending() const { return entries.size(); }

    protected:
        // The name from the Lookup, the port otherwise.
        static void findSource(kernel::ipc::PortId sender, Source& source);

    private:
        EntryQueueInt& entries;
        Terminal& terminal;
    };

    template<size_t STACK, size_t MESSAGE_QUEUE, size_t ENTRIES = 4>
    class LogPortStatic : public LogPort
    {
    public:
        LogPortStatic(Terminal& terminal, Priority priority = 0)
            : LogPort("log", etl::span<uint32_t>(stackStorage, STACK), queueStorage, entryStorage, terminal, priority)
        {
        }

    private:
        alignas(16) uint32_t stackStorage[STACK];
        kernel::ipc::Port::MessageQueue<MESSAGE_QUEUE> queueStorage;
        EntryQueue<ENTRIES> entryStorage;
    };
}
