#include "mock/RecordingOutput.hpp"

#include <libnpos/console/LogPort.hpp>
#include <libnpos/console/utils/Text.hpp>
#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/sys/log/Api.hpp>
#include <libnpos/sys/log/msg/Syslog.hpp>
#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/sys/lookup/Lookup.hpp>

#include <algorithm>

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::kernel;
using namespace npos::console;

namespace
{
    class FakeTickSource : public TickSource
    {
    public:
        Tick getTick() override { return current++; }

    private:
        Tick current = 0;
    };

    using BasePort = ipc::PortStatic<1024, 2>;

    // Ends a test that would hang (a log that is never printed, a port that waits for ever) with a failed check.
    // It has the highest priority, so nothing can starve it.
    class Watchdog : public ipc::PortStatic<512, 2>
    {
    public:
        Watchdog() : PortStatic("watchdog", 30) {}

        void process() override
        {
            nps::Scheduler::sleep(5000);
            nps::Scheduler::stop();
        }
    };

    // Port that registers a device name, waits for the log port to start and logs.
    class Driver : public BasePort
    {
    public:
        using BasePort::BasePort;

        void process() override
        {
            sys::lookup::api::registerDevice("uart0", 0);

            // The log port has the lowest priority, it starts when the others wait.
            nps::Scheduler::sleep(5);
            sys::log::write(sys::log::Level::INFO) << "from driver" << sys::log::endl;

            for(;;)
            {
                ipc::Message* message = nullptr;
                receive(&message);
                respond(message);
            }
        }
    };

    // Logs without having registered a name, then ends the test.
    class Client : public BasePort
    {
    public:
        using BasePort::BasePort;

        void process() override
        {
            // The driver logs first.
            nps::Scheduler::sleep(500);
            sys::log::write(sys::log::Level::WARNING) << "from client " << 42 << sys::log::endl;
            nps::Scheduler::stop();
        }
    };

    // Logs at once, while the console may be still busy.
    class ImmediateClient : public BasePort
    {
    public:
        using BasePort::BasePort;

        void process() override
        {
            // The console is writing to the slow device by then, the log port has started.
            nps::Scheduler::sleep(30);
            sys::log::write(sys::log::Level::WARNING) << "from client " << 42 << sys::log::endl;
            nps::Scheduler::stop();
        }
    };

    // Logs two times in a row.
    class Burst : public BasePort
    {
    public:
        using BasePort::BasePort;

        void process() override
        {
            nps::Scheduler::sleep(30);
            sys::log::write(sys::log::Level::WARNING) << "first" << sys::log::endl;
            sys::log::write(sys::log::Level::WARNING) << "second" << sys::log::endl;
            nps::Scheduler::stop();
        }
    };

    // Output that keeps the terminal busy for a while, as a device that is slow to write does.
    class SlowOutput : public mock::RecordingOutput
    {
    public:
        void write(etl::span<const uint8_t> data) override
        {
            RecordingOutput::write(data);

            if(slowDown)
                nps::Scheduler::sleep(300);
        }

        bool slowDown = true;
    };

    class Console : public BasePort
    {
    public:
        Console(Terminal& terminal, Priority priority) : BasePort("console", priority), terminal(terminal) {}

        void process() override
        {
            terminal.start();
        }

    private:
        Terminal& terminal;
    };
}

TEST_GROUP(LogPort)
{
    FakeTickSource tickSource;
    mock::RecordingOutput output;
    TerminalStatic<1> terminal{output};

    void setup() override
    {
        sys::lookup::api::lookupPort = ipc::NULL_PORT;
        sys::log::recipient = ipc::NULL_PORT;
    }

    void flush()
    {
        terminal.process(etl::span<const uint8_t>());
    }
};

// Nothing runs the port here, handle() gets messages made by hand. A caller that is not a port gets no names from the Lookup.
TEST(LogPort, PrintsTheLogWithThePortOfASenderThatHasNoName)
{
    LogPortStatic<256, 2> logPort(terminal);
    sys::log::msg::Syslog message(sys::log::Level::INFO, "hello", false);
    message.sender = 7;

    logPort.handle(message);
    logPort.flush();
    flush();

    STRCMP_EQUAL("[{7} info] hello\r\n", output.text.c_str());
    CHECK_EQUAL(0, message.output.status);
}

TEST(LogPort, MarksAMessageThatDidNotFit)
{
    LogPortStatic<256, 2> logPort(terminal);
    sys::log::msg::Syslog message(sys::log::Level::ERROR, "cut", true);
    message.sender = 7;

    logPort.handle(message);
    logPort.flush();
    flush();

    STRCMP_EQUAL("[{7} error!!!] cut\r\n", output.text.c_str());
}

TEST(LogPort, AnswersARequestThatIsNotALog)
{
    LogPortStatic<256, 2> logPort(terminal);
    ipc::Message message{};
    message.type = 0x7FFF;

    logPort.handle(message);
    logPort.flush();
    flush();

    CHECK_EQUAL(ipc::Message::MESSAGE_NOT_SUPPORTED, message.output.status);
    CHECK(output.text.empty());
}

// Ports are added to the bus in this order: lookup 0, driver 1, log port 2, client 3, watchdog 4. The log port has
// the lowest priority but the client's, which waits before it logs, so the log port is running when the logs come.
TEST(LogPort, ShowsTheNameFromTheLookupAndThePortWhenThereIsNone)
{
    sys::lookup::LookupStatic<512, 4, 4> lookup(10);
    Driver driver("driver", 8);
    LogPortStatic<1024, 2> logPort(terminal, 2);
    Client client("client", 1);
    Watchdog watchdog;

    ipc::SystemBusStatic<5> bus;
    bus.add(lookup);
    bus.add(driver);
    bus.add(logPort);
    bus.add(client);
    bus.add(watchdog);
    bus.makeActive();

    nps::SchedulerStatic<5> scheduler(tickSource);
    scheduler.add(lookup);
    scheduler.add(driver);
    scheduler.add(logPort);
    scheduler.add(client);
    scheduler.add(watchdog);
    scheduler.run();
    logPort.flush();
    flush();

    CHECK_EQUAL(logPort.getId(), sys::log::recipient);
    STRCMP_EQUAL("[uart0 info] from driver\r\n[{3} warning] from client 42\r\n", output.text.c_str());
}

TEST(LogPort, FallsBackToThePortWhenTheLookupDoesNotRun)
{
    LogPortStatic<1024, 2> logPort(terminal, 2);
    Client client("client", 1);
    Watchdog watchdog;

    ipc::SystemBusStatic<3> bus;
    bus.add(logPort);
    bus.add(client);
    bus.add(watchdog);
    bus.makeActive();

    nps::SchedulerStatic<3> scheduler(tickSource);
    scheduler.add(logPort);
    scheduler.add(client);
    scheduler.add(watchdog);
    scheduler.run();
    logPort.flush();
    flush();

    STRCMP_EQUAL("[{1} warning] from client 42\r\n", output.text.c_str());
}

// The console is writing to a slow device when the log comes. The sender gets the response at once, the log
// waits in the buffer of the port until the terminal is free, and the text of the console, which was being written,
// is not lost. The log port has the lower priority.
TEST(LogPort, KeepsTheLogInTheBufferWhileTheConsoleIsUsingTheTerminal)
{
    SlowOutput slow;
    TerminalStatic<1> busy{slow};
    LogPortStatic<1024, 2> logPort(busy, 2);
    Console console(busy, 5);
    ImmediateClient client("client", 8);
    Watchdog watchdog;

    ipc::SystemBusStatic<4> bus;
    bus.add(logPort);
    bus.add(console);
    bus.add(client);
    bus.add(watchdog);
    bus.makeActive();

    nps::SchedulerStatic<4> scheduler(tickSource);
    scheduler.add(logPort);
    scheduler.add(console);
    scheduler.add(client);
    scheduler.add(watchdog);
    scheduler.run();

    // The client was answered (it stopped the scheduler), the log is not in the terminal yet.
    STRCMP_EQUAL("npos:/> ", slow.text.c_str());
    CHECK_EQUAL(1, logPort.pending());

    // The console finishes, the port moves the log to the terminal on its own.
    slow.slowDown = false;
    scheduler.run();
    CHECK_EQUAL(0, logPort.pending());
    busy.process(etl::span<const uint8_t>());

    CHECK(slow.text.find("npos:/> ") == 0);
    CHECK(slow.text.find("[{2} warning] from client 42\r\n") != etl::string<8192>::npos);
}

TEST(LogPort, PrintsTheLogsInTheOrderTheyCame)
{
    LogPortStatic<256, 2, 4> logPort(terminal);

    for(auto text : {"one", "two", "three"})
    {
        sys::log::msg::Syslog message(sys::log::Level::INFO, text, false);
        message.sender = 7;
        logPort.handle(message);
    }

    CHECK_EQUAL(3, logPort.pending());
    CHECK(logPort.tryFlush());
    CHECK_EQUAL(0, logPort.pending());
    flush();

    STRCMP_EQUAL("[{7} info] one\r\n[{7} info] two\r\n[{7} info] three\r\n", output.text.c_str());
}

TEST(LogPort, CutsAMessageThatIsTooLongAndMarksIt)
{
    LogPortStatic<256, 2> logPort(terminal);
    etl::string<LogPort::MAX_MESSAGE_LENGTH + 10> longText(LogPort::MAX_MESSAGE_LENGTH + 10, 'X');
    sys::log::msg::Syslog message(sys::log::Level::INFO, etl::string_view(longText.c_str(), longText.size()), false);
    message.sender = 7;

    logPort.handle(message);
    logPort.flush();
    flush();

    CHECK(output.text.find("[{7} info!!!] ") == 0);
    CHECK_EQUAL(LogPort::MAX_MESSAGE_LENGTH, static_cast<size_t>(std::count(output.text.begin(), output.text.end(), 'X')));
}

// The buffer is full and the terminal is used by the console: the port flushes first (it waits for the console) and
// only then answers, so no log is lost.
TEST(LogPort, FlushesTheFullBufferBeforeItAnswers)
{
    SlowOutput slow;
    TerminalStatic<1> busy{slow};
    LogPortStatic<1024, 4, 1> logPort(busy, 2);
    Console console(busy, 5);
    Burst client("client", 8);
    Watchdog watchdog;

    ipc::SystemBusStatic<4> bus;
    bus.add(logPort);
    bus.add(console);
    bus.add(client);
    bus.add(watchdog);
    bus.makeActive();

    nps::SchedulerStatic<4> scheduler(tickSource);
    scheduler.add(logPort);
    scheduler.add(console);
    scheduler.add(client);
    scheduler.add(watchdog);
    scheduler.run();

    // The second log found the buffer (one entry) full while the console was using the terminal: the port waited for it,
    // moved the first log to the terminal and only then took the second one. Nothing is lost and the order is kept.
    CHECK_EQUAL(0, logPort.pending());
    slow.slowDown = false;
    busy.process(etl::span<const uint8_t>());

    auto first = slow.text.find("first");
    auto second = slow.text.find("second");
    CHECK(first != etl::string<8192>::npos);
    CHECK(second != etl::string<8192>::npos);
    CHECK(first < second);
}
