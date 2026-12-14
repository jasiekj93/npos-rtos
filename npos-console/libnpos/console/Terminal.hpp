#pragma once

/**
 * @file Terminal.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <etl/span.h>
#include <etl/vector.h>
#include <etl/string.h>
#include <etl/optional.h>

#include <libnpos/console/Program.hpp>
#include <libnpos/sys/Path.hpp>

namespace npos::console
{
    class Terminal : public Program::Host
    {
    public:
        static constexpr size_t LINE_SIZE = 128;
        static constexpr size_t OUTPUT_SIZE = 256;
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

        explicit Terminal(Output&, ProgramStorageInt&);

        bool addProgram(Program&);

        void process(etl::span<const uint8_t> input);

        inline void setCustomPrompt(etl::string_view prompt) { customPrompt = prompt; }
        inline void setCustomGreetings(etl::string_view greetings) { customGreetings = greetings; }

        // Program::Host
        void print(etl::string_view output) override; //ALBO <<
        void exit(Program&, int code) override;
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

        void replaceLine(etl::string_view text);
        void prompt();

        void flush();

    private:
        Output& output;
        ProgramStorageInt& programs;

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

        etl::string<LINE_SIZE> history[HISTORY_SIZE];
        size_t historyCount = 0;
        int historyIndex = -1;
        etl::string<LINE_SIZE> draft;

        etl::optional<etl::string_view> customGreetings = etl::nullopt;
        etl::optional<etl::string_view> customPrompt = etl::nullopt;
    };
}
