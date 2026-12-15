#include <libnpos/driver/Handler.hpp>
#include <libnpos/driver/handler/BackupStore.hpp>
#include <libnpos/driver/handler/LedHandler.hpp>
#include <libnpos/driver/handler/UartPolling.hpp>
#include <libnpos/sys/dev/msg/BackupRegisters.hpp>
#include <libnpos/sys/dev/msg/Led.hpp>
#include <libnpos/sys/dev/msg/Transciever.hpp>

#include "Fakes.hpp"

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::driver;
using namespace npos::sys::dev;

// The handlers that don't wait for interrupts need no scheduler: the tests give them the messages by hand.
namespace
{
    constexpr kernel::ipc::PortId OWNER = 4;
    constexpr kernel::ipc::PortId STRANGER = 6;

    kernel::ipc::Oid deviceOf(Handler& handler)
    {
        return handler.getOid();
    }

    Status open(Handler& handler, kernel::ipc::PortId sender)
    {
        msg::Open request(deviceOf(handler));
        request.sender = sender;
        handler.onOpen(request);
        return request.getStatus();
    }

    Status close(Handler& handler, kernel::ipc::PortId sender)
    {
        auto device = deviceOf(handler);
        msg::Close request(device);
        request.sender = sender;
        handler.onClose(request);
        return request.getStatus();
    }

    class TestHandler : public Handler
    {
    public:
        static constexpr kernel::ipc::Message::Type ACCEPTED = 99;

        TestHandler() : Handler("/dev/test") { setOid({2, 3}); }

        bool accepts(kernel::ipc::Message::Type type) const override { return type == ACCEPTED; }

        bool initOk = true;
        unsigned initCount = 0, deinitCount = 0, processCount = 0;

    protected:
        void process(kernel::ipc::Message& message) override { ++processCount; message.output.status = Status::SUCCESS; }
        bool initialize() override { ++initCount; return initOk; }
        void deinitialize() override { ++deinitCount; }
    };

    Status request(Handler& handler, kernel::ipc::PortId sender)
    {
        kernel::ipc::Message message{};
        message.type = TestHandler::ACCEPTED;
        message.sender = sender;
        message.output.status = 123;
        handler.onRequest(message);
        return static_cast<Status>(message.output.status);
    }
}

TEST_GROUP(Handler)
{
    TestHandler handler;
};

TEST(Handler, OpenGivesTheOidOfTheHandlerAndInitializesTheHardware)
{
    msg::Open message(handler.getOid());
    message.sender = OWNER;
    handler.onOpen(message);

    CHECK_EQUAL(Status::SUCCESS, message.getStatus());
    CHECK((kernel::ipc::Oid{2, 3} == message.getOpened()));
    CHECK_EQUAL(1, handler.initCount);
}

TEST(Handler, OpenTwiceByTheOwnerIsAnError)
{
    open(handler, OWNER);

    CHECK_EQUAL(Status::ALREADY_OPENED, open(handler, OWNER));
    CHECK_EQUAL(1, handler.initCount);
}

TEST(Handler, OpenByAnotherPortIsLocked)
{
    open(handler, OWNER);

    CHECK_EQUAL(Status::LOCKED, open(handler, STRANGER));
}

TEST(Handler, FailedInitializationDoesNotMakeAnOwner)
{
    handler.initOk = false;

    CHECK_EQUAL(Status::INIT_FAILURE, open(handler, OWNER));

    handler.initOk = true;
    CHECK_EQUAL(Status::SUCCESS, open(handler, STRANGER));
}

TEST(Handler, RequestBeforeOpenIsNotInitialized)
{
    CHECK_EQUAL(Status::NOT_INITIALIZED, request(handler, OWNER));
    CHECK_EQUAL(0, handler.processCount);
}

TEST(Handler, RequestOfAnotherPortIsLocked)
{
    open(handler, OWNER);

    CHECK_EQUAL(Status::LOCKED, request(handler, STRANGER));
    CHECK_EQUAL(0, handler.processCount);
}

TEST(Handler, RequestOfTheOwnerIsProcessed)
{
    open(handler, OWNER);

    CHECK_EQUAL(Status::SUCCESS, request(handler, OWNER));
    CHECK_EQUAL(1, handler.processCount);
}

TEST(Handler, CloseNeedsAnOpenedDeviceAndTheOwner)
{
    CHECK_EQUAL(Status::NOT_INITIALIZED, close(handler, OWNER));

    open(handler, OWNER);

    CHECK_EQUAL(Status::LOCKED, close(handler, STRANGER));
    CHECK_EQUAL(0, handler.deinitCount);
}

TEST(Handler, CloseDeinitializesAndLetsAnotherPortOpen)
{
    open(handler, OWNER);

    CHECK_EQUAL(Status::SUCCESS, close(handler, OWNER));
    CHECK_EQUAL(1, handler.deinitCount);
    CHECK_EQUAL(Status::NOT_INITIALIZED, request(handler, OWNER));
    CHECK_EQUAL(Status::SUCCESS, open(handler, STRANGER));
}

TEST_GROUP(LedHandler)
{
    fake::Led first, second;
    etl::vector<hal::Led*, 2> leds;
    handler::LedHandler handler{"/dev/led", leds};
    kernel::ipc::Oid device{2, 0};

    void setup() override
    {
        leds.push_back(&first);
        leds.push_back(&second);
        handler.setOid(device);
        open(handler, OWNER);
    }

    Status send(unsigned id, msg::Led::Operation operation)
    {
        msg::Led message(device, id, operation);
        message.sender = OWNER;
        handler.onRequest(message);
        return message.getStatus();
    }
};

TEST(LedHandler, AcceptsOnlyLedMessages)
{
    CHECK(handler.accepts(msg::Type::LED));
    CHECK(not handler.accepts(msg::Type::CLOCK));
    CHECK(not handler.accepts(msg::Type::OPEN));
}

TEST(LedHandler, SwitchesTheLedOfTheGivenId)
{
    CHECK_EQUAL(Status::SUCCESS, send(1, msg::Led::ON));
    CHECK_EQUAL(Status::SUCCESS, send(0, msg::Led::TOGGLE));
    CHECK_EQUAL(Status::SUCCESS, send(1, msg::Led::OFF));

    CHECK_EQUAL(0, first.onCount + first.offCount);
    CHECK_EQUAL(1, first.toggleCount);
    CHECK_EQUAL(1, second.onCount);
    CHECK_EQUAL(1, second.offCount);
    CHECK_EQUAL(0, second.toggleCount);
}

TEST(LedHandler, RefusesAnUnknownLed)
{
    CHECK_EQUAL(Status::INVALID_PARAMETER, send(2, msg::Led::ON));
    CHECK_EQUAL(0, first.onCount + second.onCount);
}

TEST(LedHandler, RefusesAnUnknownOperation)
{
    CHECK_EQUAL(Status::INVALID_OPERATION, send(0, static_cast<msg::Led::Operation>(9)));
}

TEST_GROUP(BackupStore)
{
    fake::BackupRegisters registers;
    handler::BackupStore handler{"/dev/backup", registers};
    kernel::ipc::Oid device{2, 1};

    void setup() override
    {
        handler.setOid(device);
    }

    Status send(msg::BackupRegisters::Operation operation, unsigned reg, uint32_t& value)
    {
        msg::BackupRegisters message(device, operation, reg, value);
        message.sender = OWNER;
        handler.onRequest(message);
        return message.getStatus();
    }
};

TEST(BackupStore, EnablesTheAccessOnOpenAndDisablesItOnClose)
{
    CHECK(not registers.enabled);

    open(handler, OWNER);
    CHECK(registers.enabled);

    close(handler, OWNER);
    CHECK(not registers.enabled);
}

TEST(BackupStore, WritesAndReadsTheRegister)
{
    open(handler, OWNER);
    uint32_t value = 0xCAFE;

    CHECK_EQUAL(Status::SUCCESS, send(msg::BackupRegisters::WRITE, 5, value));
    CHECK_EQUAL(0xCAFE, registers.values[5]);

    value = 0;
    CHECK_EQUAL(Status::SUCCESS, send(msg::BackupRegisters::READ, 5, value));
    CHECK_EQUAL(0xCAFE, value);
}

// The register number must not spoil the oid of the device in the message, the port uses it to find the handler.
TEST(BackupStore, TheRegisterDoesNotChangeTheTargetOfTheMessage)
{
    uint32_t value = 0;
    msg::BackupRegisters message(device, msg::BackupRegisters::WRITE, 17, value);

    CHECK((device == message.input.link.target));
    CHECK_EQUAL(17, message.getRegister());
}

TEST(BackupStore, RefusesARegisterThatDoesNotExist)
{
    open(handler, OWNER);
    uint32_t value = 1;

    CHECK_EQUAL(Status::INVALID_PARAMETER, send(msg::BackupRegisters::WRITE, hal::BackupRegisters::COUNT, value));
}

TEST(BackupStore, RefusesAnUnknownOperation)
{
    open(handler, OWNER);
    uint32_t value = 1;

    CHECK_EQUAL(Status::INVALID_OPERATION, send(static_cast<msg::BackupRegisters::Operation>(7), 0, value));
}

TEST_GROUP(UartPollingHandler)
{
    fake::UartPolling uart;
    handler::UartPolling handler{"/dev/uart", uart};
    kernel::ipc::Oid device{2, 2};

    void setup() override
    {
        handler.setOid(device);
        open(handler, OWNER);
    }

    msg::Transciever send(msg::Transciever::Operation operation, etl::span<uint8_t> buffer)
    {
        msg::Transciever message(device, operation, buffer.size(), buffer);
        message.sender = OWNER;
        handler.onRequest(message);
        return message;
    }
};

TEST(UartPollingHandler, ReadsTheRequestedNumberOfBytes)
{
    uint8_t buffer[3] = {};
    auto message = send(msg::Transciever::READ, buffer);

    CHECK_EQUAL(Status::SUCCESS, message.getStatus());
    CHECK_EQUAL(3, message.getOutputLength());
    CHECK_EQUAL(0x30, buffer[0]);
    CHECK_EQUAL(0x32, buffer[2]);
}

TEST(UartPollingHandler, ReportsAFailedRead)
{
    uart.receiveOk = false;
    uint8_t buffer[3] = {};
    auto message = send(msg::Transciever::READ, buffer);

    CHECK_EQUAL(Status::DEVICE_ERROR, message.getStatus());
    CHECK_EQUAL(0, message.getOutputLength());
}

TEST(UartPollingHandler, WritesTheBytes)
{
    uint8_t buffer[] = {1, 2, 3, 4};
    auto message = send(msg::Transciever::WRITE, buffer);

    CHECK_EQUAL(Status::SUCCESS, message.getStatus());
    CHECK_EQUAL(4, message.getOutputLength());
    CHECK_EQUAL(4, uart.transmitted.size());
    CHECK_EQUAL(3, uart.transmitted[2]);
}

TEST(UartPollingHandler, ReportsAFailedWrite)
{
    uart.transmitOk = false;
    uint8_t buffer[] = {1};
    auto message = send(msg::Transciever::WRITE, buffer);

    CHECK_EQUAL(Status::DEVICE_ERROR, message.getStatus());
    CHECK_EQUAL(0, message.getOutputLength());
}

TEST(UartPollingHandler, RefusesAnUnknownOperation)
{
    uint8_t buffer[1] = {};
    auto message = send(static_cast<msg::Transciever::Operation>(5), buffer);

    CHECK_EQUAL(Status::INVALID_OPERATION, message.getStatus());
}
