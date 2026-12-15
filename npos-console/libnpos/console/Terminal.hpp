#pragma once

/**
 * @file Terminal.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <cstdint>

#include <etl/span.h>
#include <etl/vector.h>
#include <etl/string.h>
#include <etl/optional.h>

#include <libnpos/console/Program.hpp>
#include <libnpos/sys/Path.hpp>
#include <libnpos/sys/log/Log.hpp>

namespace npos::console
{
    /**
     * @brief The logic of a text terminal: line editing, history, running programs and printing logs. It knows nothing
     * about the device, the text goes out through the Output.
     *
     * Two fibers use it: the one that owns the Output (console::Port) calls start() and process(), and the log port calls
     * log(). Only the first one writes to the Output, the log port just puts the text in the buffer, which goes out
     * with the next process(). The terminal has a mutex for the time the owner is inside of it (a program that waits
     * for the filesystem or the Output that waits for the device give the control to the log port): log() fails then
     * and has to be repeated.
     */
    class Terminal : public Program::Host
    {
    public:
        static constexpr size_t LINE_SIZE = 128;
        static constexpr size_t OUTPUT_SIZE = 512;
        static constexpr size_t HISTORY_SIZE = 5;

        class Output
        {
        public:
            virtual ~Output() = default;

            virtual void write(etl::span<const uint8_t> data) = 0;
        };

        using ProgramStorageInt = etl::ivector<Program*>;

        template<size_t N>
        using ProgramStorage = etl::vector<Program*, N>;

        Terminal(Output&, ProgramStorageInt&);

        bool addProgram(Program&);

        // Prints the greetings and the first prompt. Only for the owner of the Output.
        void start();

        // Handles the typed bytes and sends what was printed to the Output. Only for the owner of the Output.
        void process(etl::span<const uint8_t> input);

        /**
         * @brief Prints a log line over the line that is being edited, the line comes back under it. The text waits in the
         * buffer, nothing is written to the Output here. A log that does not fit in the buffer is dropped, and the next
         * one that is printed tells how many were lost.
         *
         * @param source who sent the log: its name, or its port.
         * @return false when the terminal is busy: the call has to be repeated later. True when the log was
         * handled, also when it was dropped because of the level or the full buffer.
         */
        bool log(sys::log::Level level, etl::string_view source, etl::string_view message, bool overflow);

        // The logs below this level are dropped.
        inline void setLogLevel(sys::log::Level level) { logLevel = level; }
        inline sys::log::Level getLogLevel() const { return logLevel; }

        // The views have to outlive the terminal.
        inline void setCustomPrompt(etl::string_view prompt) { customPrompt = prompt; }
        inline void setCustomGreetings(etl::string_view greetings) { customGreetings = greetings; }

        // Program::Host
        void print(etl::string_view text) override;
        etl::string_view getWorkingDirectory() const override;
        bool setWorkingDirectory(etl::string_view path) override;

    protected:
        enum class Escape { NONE, ESC, CSI, SS3 };

        void onByte(uint8_t);
        void onSequence(uint8_t final, size_t number);

        void historyPrevious();
        void historyNext();
        void remember();

        void insert(char c);
        void backspace();
        void erase();
        void moveTo(size_t position);
        void move(size_t count, char direction);
        void redraw();
        void replaceLine(etl::string_view text);

        void enter();
        void execute();
        void help();
        void prompt();
        void printPrompt();

        // Puts the text in the buffer, expanding "\n" to "\r\n". A full buffer is sent to the Output, but not
        // when the buffer is being filled by log(): the text that does not fit is cut off then.
        void emit(etl::string_view text);
        void flush();

    private:
        // The fibers give the control away only in the calls of the owner, so a flag is enough.
        class Mutex
        {
        public:
            inline bool tryLock() { if(locked) return false; locked = true; return true; }
            inline void unlock() { locked = false; }

        private:
            bool locked = false;
        };

        class Lock
        {
        public:
            explicit Lock(Mutex& mutex) : mutex(mutex), owned(mutex.tryLock()) {}
            ~Lock() { if(owned) mutex.unlock(); }

            Lock(const Lock&) = delete;
            Lock& operator=(const Lock&) = delete;

            inline bool owns() const { return owned; }

        private:
            Mutex& mutex;
            bool owned;
        };

        Output& output;
        ProgramStorageInt& programs;
        Mutex mutex;

        Escape escape = Escape::NONE;
        size_t param = 0;
        bool afterSeparator = false;
        uint8_t lastInput = 0;
        char lastOutput = 0;

        sys::Path cwd = "/";
        size_t cursor = 0;
        bool promptShown = false;

        etl::string<LINE_SIZE> line;
        etl::vector<uint8_t, OUTPUT_SIZE> pending;
        bool flushAllowed = true;
        bool overflowed = false;

        sys::log::Level logLevel = sys::log::Level::DEBUG;
        size_t droppedLogs = 0;

        etl::string<LINE_SIZE> history[HISTORY_SIZE];
        size_t historyCount = 0;
        int historyIndex = -1;
        etl::string<LINE_SIZE> draft;

        etl::optional<etl::string_view> customGreetings = etl::nullopt;
        etl::optional<etl::string_view> customPrompt = etl::nullopt;
    };

    template<size_t PROGRAMS>
    class TerminalStatic : public Terminal
    {
    public:
        explicit TerminalStatic(Output& output)
            : Terminal(output, programStorage)
        {
        }

    private:
        ProgramStorage<PROGRAMS> programStorage;
    };
}
