#include <cstring>

#include <etl/string.h>

#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/sys/lookup/Lookup.hpp>
#include <libnpos/driver/Port.hpp>
#include <libnpos/driver/handler/UartInterrupt.hpp>
#include <libnpos/console/Port.hpp>
#include <libnpos/console/program/Pwd.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::kernel;

namespace
{
    class FakeTickSource : public TickSource
    {
    public:
        Tick getTick() override { return current++; }

    private:
        Tick current = 0;
    };

    // Uart that "receives" the chunks it was given, one for every receiveIt, and then fails.
    class FakeUart : public driver::hal::UartInterrupt
    {
    public:
        bool init() override { initCount++; return not failInit; }
        void deinit() override { deinitCount++; }

        bool transmitIt(const uint8_t* data, size_t size) override
        {
            sent.append(reinterpret_cast<const char*>(data), size);

            auto* handler = handlers[Channel::TRANSMIT];

            if(handler != nullptr)
            {
                handler->code = Event::TRANSMIT_COMPLETE;
                handler->handled = true;
            }

            return true;
        }

        bool receiveIt(uint8_t* data, size_t size) override
        {
            receiveCalls++;

            if(next >= chunks)
                return false;

            auto length = std::strlen(input[next]);
            std::memcpy(data, input[next], length);
            next++;

            auto* handler = handlers[Channel::RECEIVE];

            if(handler != nullptr)
            {
                handler->code = Event::RECEIVE_COMPLETE;
                handler->value = static_cast<uint32_t>(length);
                handler->handled = true;
            }

            return true;
        }

        void setInterruptHandler(driver::Interrupt* value, driver::Channel channel = 0) override { handlers[channel] = value; }
        void clearInterruptHandler(driver::Channel channel = 0) override { handlers[channel] = nullptr; }

        const char* input[4] = {};
        size_t chunks = 0;
        size_t next = 0;
        bool failInit = false;

        etl::string<1024> sent;
        size_t receiveCalls = 0;
        int initCount = 0;
        int deinitCount = 0;

    private:
        driver::Interrupt* handlers[2] = {};
    };

    // Ends the test when the others had time to do all they could. It has the highest priority, so a port that
    // never stops (a bug) fails the test instead of hanging it.
    class Stopper : public ipc::PortStatic<512, 2>
    {
    public:
        Stopper() : PortStatic("stopper", 20) {}

        void process() override
        {
            nps::Scheduler::sleep(2000);
            nps::Scheduler::stop();
        }
    };
}

namespace
{
    bool endsWith(const etl::string<1024>& text, etl::string_view suffix)
    {
        return text.size() >= suffix.size()
            and etl::string_view(text.c_str() + text.size() - suffix.size(), suffix.size()) == suffix;
    }
}

TEST_GROUP(ConsolePort)
{
    FakeTickSource tickSource;
    FakeUart uart;
    driver::handler::UartInterrupt uartHandler{"/dev/uart", uart};
    console::program::Pwd pwd;

    void setup() override
    {
        sys::lookup::api::lookupPort = ipc::NULL_PORT;
    }

    // Ports: lookup 0, drivers 1, console 2, stopper 3.
    void run(console::Port& port)
    {
        sys::lookup::LookupStatic<1024, 8, 8> lookup(10);
        driver::PortStatic<1024, 4, 2> drivers("drivers", 8);
        Stopper stopper;

        drivers.add(uartHandler);

        ipc::SystemBusStatic<4> bus;
        bus.add(lookup);
        bus.add(drivers);
        bus.add(port);
        bus.add(stopper);
        bus.makeActive();

        nps::SchedulerStatic<4> scheduler(tickSource);
        scheduler.add(lookup);
        scheduler.add(drivers);
        scheduler.add(port);
        scheduler.add(stopper);
        scheduler.run();
    }
};

TEST(ConsolePort, PrintsThePromptReadsTheTypedLineRunsTheCommandAndPrintsThePromptAgain)
{
    console::PortStatic<2048, 2, 4> port("console", "/dev/uart", 5);
    port.getTerminal().addProgram(pwd);
    uart.input[0] = "pwd\r";
    uart.chunks = 1;

    run(port);

    CHECK(endsWith(uart.sent, "npos:/> pwd\r\n/\r\nnpos:/> "));
}

TEST(ConsolePort, PrintsTheGreetingsBeforeTheFirstPrompt)
{
    console::PortStatic<2048, 2, 4> port("console", "/dev/uart", 5);
    port.setGreetings("Welcome");

    run(port);

    STRCMP_EQUAL("Welcome\r\nnpos:/> ", uart.sent.c_str());
}

TEST(ConsolePort, PrintsTheVersionAndAHintWhenThereAreNoCustomGreetings)
{
    console::PortStatic<2048, 2, 4> port("console", "/dev/uart", 5);

    run(port);

    CHECK(uart.sent.find("Welcome to npos ") != etl::string<1024>::npos);
    CHECK(endsWith(uart.sent, "available programs.\r\nnpos:/> "));
}

TEST(ConsolePort, HandlesTheBytesOfManyReads)
{
    console::PortStatic<2048, 2, 4> port("console", "/dev/uart", 5);
    port.getTerminal().addProgram(pwd);
    uart.input[0] = "p";
    uart.input[1] = "wd";
    uart.input[2] = "\r";
    uart.chunks = 3;

    run(port);

    CHECK(uart.sent.find("pwd\r\n/\r\n") != etl::string<1024>::npos);
}

TEST(ConsolePort, GivesUpAfterThreeReadsThatFailedInARowAndClosesTheDevice)
{
    console::PortStatic<2048, 2, 4> port("console", "/dev/uart", 5);
    uart.chunks = 0;

    run(port);

    CHECK_EQUAL(console::Port::MAX_READ_ERRORS, uart.receiveCalls);
    CHECK_EQUAL(1, uart.deinitCount);
}

TEST(ConsolePort, AReadThatWorkedStartsTheCountOfErrorsAgain)
{
    console::PortStatic<2048, 2, 4> port("console", "/dev/uart", 5);
    uart.input[0] = "\r";
    uart.chunks = 1;

    run(port);

    // One read that worked, then the errors: it takes all three to stop.
    CHECK_EQUAL(1 + console::Port::MAX_READ_ERRORS, uart.receiveCalls);
}

TEST(ConsolePort, DoesNothingWhenTheDeviceCannotBeOpened)
{
    console::PortStatic<2048, 2, 4> port("console", "/dev/uart", 5);
    uart.failInit = true;

    run(port);

    CHECK_EQUAL(0, uart.receiveCalls);
    STRCMP_EQUAL("", uart.sent.c_str());
}

TEST(ConsolePort, DoesNothingWhenThereIsNoSuchDevice)
{
    console::PortStatic<2048, 2, 4> port("console", "/dev/nothing", 5);

    run(port);

    CHECK_EQUAL(0, uart.initCount);
    STRCMP_EQUAL("", uart.sent.c_str());
}
