#include "mock/RecordingOutput.hpp"

#include <algorithm>
#include <cstring>

#include <libnpos/console/Terminal.hpp>
#include <libnpos/console/utils/Text.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::console;

namespace
{
    // Remembers how it was started, prints what it is told to and may change the working directory.
    class FakeProgram : public Program
    {
    public:
        explicit FakeProgram(etl::string_view name) : Program(name, "fake - a test program") {}

        int start(etl::string_view args) override
        {
            runs++;
            lastArgs.assign(args.data(), args.size());

            for(size_t i = 0; i < repeat; i++)
                host->print(reply);

            if(not changeDirectory.empty())
                changeDirectoryResult = host->setWorkingDirectory(etl::string_view(changeDirectory.c_str(), changeDirectory.size()));

            return 0;
        }

        etl::string_view arguments() const
        {
            return utils::text::trim(etl::string_view(lastArgs.c_str(), lastArgs.size()));
        }

        size_t runs = 0;
        etl::string<64> lastArgs;
        etl::string<128> reply;
        size_t repeat = 1;
        etl::string<80> changeDirectory;
        bool changeDirectoryResult = false;
    };

    // Writes a log from inside of a write, that is when the owner of the terminal waits for the device.
    class BusyProbe : public mock::RecordingOutput
    {
    public:
        void write(etl::span<const uint8_t> data) override
        {
            RecordingOutput::write(data);

            if(terminal != nullptr)
            {
                logResult = terminal->log(sys::log::Level::INFO, "probe", "busy", false);
                terminal = nullptr;
            }
        }

        Terminal* terminal = nullptr;
        bool logResult = true;
    };

    size_t count(etl::string_view text, etl::string_view needle)
    {
        size_t result = 0;

        for(size_t position = text.find(needle); position != etl::string_view::npos; position = text.find(needle, position + needle.size()))
            result++;

        return result;
    }

    constexpr const char* PROMPT = "npos:/> ";
}

TEST_GROUP(Terminal)
{
    mock::RecordingOutput output;
    TerminalStatic<4> terminal{output};
    FakeProgram fake{"fake"};

    void setup() override
    {
        terminal.addProgram(fake);
    }

    void type(etl::string_view text)
    {
        terminal.process(etl::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
    }

    // Starts the terminal and forgets the first prompt.
    void start()
    {
        terminal.start();
        output.take();
    }

    // Sends what the log calls left in the buffer.
    void flush()
    {
        terminal.process(etl::span<const uint8_t>());
    }
};

TEST(Terminal, StartPrintsThePrompt)
{
    terminal.start();

    STRCMP_EQUAL(PROMPT, output.text.c_str());
}

TEST(Terminal, StartPrintsTheGreetingsBeforeThePrompt)
{
    terminal.setCustomGreetings("Welcome");
    terminal.start();

    STRCMP_EQUAL("Welcome\r\nnpos:/> ", output.text.c_str());
}

TEST(Terminal, PromptCanBeCustomized)
{
    terminal.setCustomPrompt("dev:");
    terminal.start();

    STRCMP_EQUAL("dev:/> ", output.text.c_str());
}

TEST(Terminal, ProgramsAreLimitedByTheStorage)
{
    TerminalStatic<1> small{output};
    FakeProgram other{"other"};

    CHECK(small.addProgram(other));
    CHECK(not small.addProgram(fake));
}

TEST(Terminal, RunsAProgramWithItsArgumentsAndPrintsThePromptAfterIt)
{
    start();
    fake.reply = "ok\r\n";

    type("fake one two\r");

    CHECK_EQUAL(1, fake.runs);
    CHECK(fake.arguments() == "one two");
    STRCMP_EQUAL("fake one two\r\nok\r\nnpos:/> ", output.text.c_str());
}

TEST(Terminal, EnterOnAnEmptyLineOnlyPrintsThePrompt)
{
    start();

    type("\r");

    STRCMP_EQUAL("\r\nnpos:/> ", output.text.c_str());
}

TEST(Terminal, ReportsAnUnknownCommand)
{
    start();

    type("nope\r");

    STRCMP_EQUAL("nope\r\nnope: command not found\r\nnpos:/> ", output.text.c_str());
}

TEST(Terminal, HelpListsTheCommands)
{
    start();

    type("help\r");

    CHECK(count(output.text.c_str(), "help - list commands") == 1);
    CHECK(count(output.text.c_str(), "clear - clear screen") == 1);
    CHECK(count(output.text.c_str(), "fake - a test program") == 1);
}

TEST(Terminal, ClearWipesTheScreen)
{
    start();

    type("clear\r");

    CHECK(count(output.text.c_str(), "\x1b[2J\x1b[H") == 1);
}

TEST(Terminal, ExpandsNewLinesOfProgramsButNotTheOnesThatAreCrLfAlready)
{
    start();
    fake.reply = "a\nb\r\nc\n";

    type("fake\r");

    STRCMP_EQUAL("fake\r\na\r\nb\r\nc\r\nnpos:/> ", output.text.c_str());
}

TEST(Terminal, MovesThePromptToANewLineWhenTheProgramDoesNotEndTheLastOne)
{
    start();
    fake.reply = "x";

    type("fake\r");

    STRCMP_EQUAL("fake\r\nx\r\nnpos:/> ", output.text.c_str());
}

TEST(Terminal, BackspaceRemovesTheCharacterBeforeTheCursor)
{
    start();

    type("fake ab\x7f" "c\r");

    CHECK(fake.arguments() == "ac");
}

TEST(Terminal, CursorKeysMoveTheEditedPosition)
{
    start();

    type("fake ac\x1b[D" "b\r");

    CHECK(fake.arguments() == "abc");
}

TEST(Terminal, HomeKeyAndControlAGoToTheStartOfTheLine)
{
    start();

    type("ake x\x01" "f\r");

    CHECK_EQUAL(1, fake.runs);
    CHECK(fake.arguments() == "x");
}

TEST(Terminal, DeleteRemovesTheCharacterUnderTheCursor)
{
    start();

    type("fake ax\x1b[D\x1b[3~\r");

    CHECK(fake.arguments() == "a");
}

TEST(Terminal, UpArrowBringsBackThePreviousCommand)
{
    start();

    type("fake one\r");
    type("\x1b[A\r");

    CHECK_EQUAL(2, fake.runs);
    CHECK(fake.arguments() == "one");
}

TEST(Terminal, DownArrowBringsBackTheLineThatWasBeingTyped)
{
    start();
    type("fake one\r");

    type("fake tw\x1b[A\x1b[B" "o\r");

    CHECK_EQUAL(2, fake.runs);
    CHECK(fake.arguments() == "two");
}

TEST(Terminal, ControlCDropsTheLine)
{
    start();

    type("fake x\x03\r");

    CHECK_EQUAL(0, fake.runs);
    CHECK_EQUAL(1, count(output.text.c_str(), "^C\r\n"));
}

TEST(Terminal, CrLfIsOneEnterAndLfAloneIsAnEnterToo)
{
    start();

    type("fake a\r\n");
    type("fake b\n");

    CHECK_EQUAL(2, fake.runs);
    CHECK(fake.arguments() == "b");
}

TEST(Terminal, ProgramsChangeTheWorkingDirectoryShownInThePrompt)
{
    start();
    fake.changeDirectory = "/ram";

    type("fake\r");

    CHECK(fake.changeDirectoryResult);
    CHECK_EQUAL(1, count(output.text.c_str(), "npos:/ram> "));
    CHECK(terminal.getWorkingDirectory() == "/ram");
}

TEST(Terminal, RefusesAWorkingDirectoryThatDoesNotFit)
{
    start();
    etl::string<sys::MAX_PATH_LENGTH + 1> tooLong(sys::MAX_PATH_LENGTH + 1, '/');

    CHECK(not terminal.setWorkingDirectory(etl::string_view(tooLong.c_str(), tooLong.size())));
    CHECK(terminal.getWorkingDirectory() == "/");
}

TEST(Terminal, WritesToTheOutputOnceForTheBytesItGot)
{
    terminal.start();
    CHECK_EQUAL(1, output.writes);

    type("fake\r");
    CHECK_EQUAL(2, output.writes);
}

TEST(Terminal, SendsAFullBufferBeforeTheProgramPrintsMore)
{
    start();
    fake.reply.assign(100, 'x');
    fake.repeat = 20;

    type("fake\r");

    CHECK(output.writes > 1);
    CHECK_EQUAL(2000, static_cast<size_t>(std::count(output.text.begin(), output.text.end(), 'x')));
}

TEST(Terminal, LogIsPrintedOverTheEditedLineAndTheLineComesBack)
{
    start();
    type("fake ab");
    output.take();

    CHECK(terminal.log(sys::log::Level::INFO, "uart0", "hello", false));
    CHECK(output.text.empty());

    flush();
    STRCMP_EQUAL("\r\x1b[K[uart0 info] hello\r\n\rnpos:/> fake ab\x1b[K", output.text.c_str());
}

TEST(Terminal, LogPutsTheCursorBackWhereItWas)
{
    start();
    type("fake ab\x1b[D");
    output.take();

    terminal.log(sys::log::Level::INFO, "uart0", "hello", false);
    flush();

    CHECK(count(output.text.c_str(), "fake ab\x1b[K\x1b[1D") == 1);
}

TEST(Terminal, LogBeforeStartHasNoLineToRedraw)
{
    terminal.log(sys::log::Level::INFO, "uart0", "hello", false);
    flush();

    STRCMP_EQUAL("[uart0 info] hello\r\n", output.text.c_str());
}

TEST(Terminal, LogOfAnOverflowedMessageIsMarked)
{
    terminal.log(sys::log::Level::ERROR, "{3}", "cut", true);
    flush();

    STRCMP_EQUAL("[{3} error!!!] cut\r\n", output.text.c_str());
}

TEST(Terminal, LogsBelowTheLevelAreIgnored)
{
    terminal.setLogLevel(sys::log::Level::WARNING);

    CHECK(terminal.log(sys::log::Level::INFO, "a", "quiet", false));
    CHECK(terminal.log(sys::log::Level::WARNING, "a", "loud", false));
    flush();

    STRCMP_EQUAL("[a warning] loud\r\n", output.text.c_str());
}

TEST(Terminal, LogDoesNotWriteToTheOutputItself)
{
    start();
    auto writes = output.writes;

    terminal.log(sys::log::Level::INFO, "a", "b", false);

    CHECK_EQUAL(writes, output.writes);
}

TEST(Terminal, LogHasToWaitWhileTheOwnerWritesToTheDevice)
{
    BusyProbe probe;
    TerminalStatic<1> busy{probe};
    probe.terminal = &busy;

    busy.start();

    CHECK(not probe.logResult);
    CHECK(busy.log(sys::log::Level::INFO, "probe", "later", false));

    busy.process(etl::span<const uint8_t>());
    CHECK_EQUAL(0, count(probe.text.c_str(), "busy"));
    CHECK_EQUAL(1, count(probe.text.c_str(), "[probe info] later"));
}

TEST(Terminal, LogsThatDoNotFitAreDroppedWholeAndTheNextOneTellsHowManyWereLost)
{
    start();
    etl::string<100> message(100, 'X');

    for(int i = 0; i < 6; i++)
        CHECK(terminal.log(sys::log::Level::INFO, "src", etl::string_view(message.c_str(), message.size()), false));

    flush();
    size_t fitted = count(output.text.c_str(), etl::string_view(message.c_str(), message.size()));

    CHECK(fitted >= 1 and fitted < 6);
    CHECK_EQUAL(fitted * 100, static_cast<size_t>(std::count(output.text.begin(), output.text.end(), 'X')));
    CHECK_EQUAL(0, count(output.text.c_str(), "lost"));
    output.take();

    terminal.log(sys::log::Level::INFO, "src", "after", false);
    flush();

    etl::string<16> expected("[");
    utils::text::appendNumber(expected, static_cast<uint32_t>(6 - fitted));
    expected.append(" logs lost]");
    CHECK_EQUAL(1, count(output.text.c_str(), etl::string_view(expected.c_str(), expected.size())));
}
