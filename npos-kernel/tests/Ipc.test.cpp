#include <libnpos/kernel/ipc/SystemBus.hpp>

#include "Support.hpp"

#include <CppUTest/TestHarness.h>

using namespace npos::kernel;
using namespace npos::kernel::test;

namespace
{
    class FnPort : public ipc::PortStatic<1024, 2>
    {
    public:
        using Body = void (*)(FnPort&);

        FnPort(const char* name, Body body, Priority priority)
            : ipc::PortStatic<1024, 2>(name, priority), body(body)
        {
        }

        void process() override { body(*this); }

    private:
        Body body;
    };

    using Hook = void (*)();

    Hook closerHook = nullptr;
    volatile bool go = false;
    bool blockedEarly = false;

    ipc::PortId serverId = ipc::NULL_PORT;
    ipc::PortId clientId = ipc::NULL_PORT;
    ipc::PortId lastSender = ipc::NULL_PORT;
    ipc::Message::Type lastType = 0;
    ipc::Message::Status clientStatus = 0;
    ipc::Message::Status secondStatus = 0;
    const ipc::Port* currentPort = nullptr;
    const ipc::Port* currentPortOfFiber = nullptr;
    const ipc::Port* fullPort = nullptr;

    // The fiber with the lowest priority runs only when no other fiber is ready, so it ends the test
    // when the ports are done or when they wait for each other for good.
    void closerEntry(void*)
    {
        if(closerHook != nullptr)
            closerHook();

        nps::Scheduler::stop();
    }

    void answer(FnPort& port, ipc::Message::Status status)
    {
        ipc::Message* message = nullptr;

        port.receive(&message);
        lastSender = message->sender;
        lastType = message->type;
        message->output.status = status;
        port.respond(message);
    }

    void serve(FnPort& port)
    {
        for(;;)
            answer(port, 5);
    }

    void askServer(FnPort& port)
    {
        ipc::Message message{};
        message.type = 7;
        clientId = port.getId();

        port.send(message, serverId);
        clientStatus = message.output.status;
    }

    void askNobody(FnPort& port)
    {
        ipc::Message message{};

        port.send(message, 77);
        clientStatus = message.output.status;
    }

    void askMyself(FnPort& port)
    {
        ipc::Message message{};

        port.send(message, port.getId());
        clientStatus = message.output.status;
    }

    void askInTurns(FnPort& port)
    {
        ipc::Message first{}, second{};
        first.type = 1;
        second.type = 2;

        port.send(first, serverId);
        clientStatus = first.output.status;
        port.send(second, serverId);
        secondStatus = second.output.status;
    }

    void rememberCurrentPort(FnPort&)
    {
        currentPort = ipc::SystemBus::getCurrentPort();
    }

    void serveAfterTheGo(FnPort& port)
    {
        ipc::Message* message = nullptr;

        port.receive(&message);
        mark('1');
        nps::Scheduler::waitForEvent(go);
        mark('b');
        message->output.status = 1;
        port.respond(message);

        for(;;)
            answer(port, 2);
    }

    void askThenReceive(FnPort& port)
    {
        ipc::Message first{};
        first.type = 1;

        port.send(first, serverId);
        mark('a');

        ipc::Message* message = nullptr;
        port.receive(&message);
        mark('r');
        message->output.status = 3;
        port.respond(message);
    }

    void askTheBlockedPort(FnPort& port)
    {
        ipc::Message message{};
        message.type = 2;

        port.send(message, clientId);
        clientStatus = message.output.status;
        mark('c');
    }

    void checkNobodyRanYet()
    {
        blockedEarly = traceIs("1");
        go = true;
        nps::Scheduler::yield();
    }

    void onQueueFull(ipc::Port& port)
    {
        fullPort = &port;
    }

    class Rig
    {
    public:
        Rig() : closer("closer", closerEntry, nullptr, 0)
        {
            scheduler.add(closer);
        }

        void add(FnPort& port)
        {
            CHECK(bus.add(port));
            CHECK(scheduler.add(port));
        }

        ipc::SystemBusStatic<4> bus;
        CountingTickSource tick;
        nps::SchedulerStatic<8> scheduler{tick};
        nps::FiberStatic<512> closer;
    };
}

TEST_GROUP(Ipc)
{
    void setup() override
    {
        trace().clear();
        closerHook = nullptr;
        go = false;
        blockedEarly = false;
        serverId = clientId = lastSender = ipc::NULL_PORT;
        lastType = 0;
        clientStatus = secondStatus = 0;
        currentPort = currentPortOfFiber = fullPort = nullptr;
    }
};

TEST(Ipc, SystemBusGivesThePortsConsecutiveIdsFromTheStartId)
{
    ipc::SystemBusStatic<4> bus(3);
    FnPort first("first", rememberCurrentPort, 1), second("second", rememberCurrentPort, 1);

    CHECK(bus.add(first));
    CHECK(bus.add(second));

    CHECK_EQUAL(3, first.getId());
    CHECK_EQUAL(4, second.getId());
}

TEST(Ipc, SystemBusRefusesPortsWhenFull)
{
    ipc::SystemBusStatic<1> bus;
    FnPort first("first", rememberCurrentPort, 1), second("second", rememberCurrentPort, 1);

    CHECK(bus.add(first));
    CHECK(not bus.add(second));
    CHECK_EQUAL(ipc::NULL_PORT, second.getId());
}

TEST(Ipc, SystemBusDoesNotGiveTheNullPortId)
{
    ipc::SystemBusStatic<4> bus(ipc::NULL_PORT - 1);
    FnPort first("first", rememberCurrentPort, 1), second("second", rememberCurrentPort, 1);

    CHECK(bus.add(first));
    CHECK(not bus.add(second));
}

TEST(Ipc, SendFailsWhenThereIsNoSuchPort)
{
    ipc::SystemBusStatic<4> bus(2);
    FnPort port("port", rememberCurrentPort, 1);
    bus.add(port);
    ipc::Message message{};

    CHECK(not ipc::SystemBus::send(&message, 1));
    CHECK(not ipc::SystemBus::send(&message, 3));
    CHECK(ipc::SystemBus::send(&message, 2));
}

TEST(Ipc, SendFailsAndCallsTheCallbackWhenTheQueueIsFull)
{
    ipc::SystemBusStatic<4> bus;
    FnPort port("port", rememberCurrentPort, 1);
    bus.add(port);
    bus.setPortFullCallback(onQueueFull);
    ipc::Message first{}, second{}, third{};

    CHECK(ipc::SystemBus::send(&first, port.getId()));
    CHECK(ipc::SystemBus::send(&second, port.getId()));
    POINTERS_EQUAL(nullptr, fullPort);

    CHECK(not ipc::SystemBus::send(&third, port.getId()));
    POINTERS_EQUAL(&port, fullPort);
}

TEST(Ipc, ARequestReachesThePortAndTheResponseComesBack)
{
    Rig rig;
    FnPort server("server", serve, 5), client("client", askServer, 3);
    rig.add(server);
    rig.add(client);
    serverId = server.getId();

    rig.scheduler.run();

    CHECK_EQUAL(client.getId(), lastSender);
    CHECK_EQUAL(7, lastType);
    CHECK_EQUAL(5, clientStatus);
}

TEST(Ipc, ARequestWorksWhenTheClientRunsBeforeTheServerIsWaiting)
{
    Rig rig;
    FnPort client("client", askServer, 8), server("server", serve, 5);
    rig.add(client);
    rig.add(server);
    serverId = server.getId();

    rig.scheduler.run();

    CHECK_EQUAL(client.getId(), lastSender);
    CHECK_EQUAL(5, clientStatus);
}

TEST(Ipc, SendToAPortThatDoesNotExistReportsRecipientNotFoundWithoutBlocking)
{
    Rig rig;
    FnPort client("client", askNobody, 3);
    rig.add(client);

    rig.scheduler.run();

    CHECK_EQUAL(ipc::Message::RECIPIENT_NOT_FOUND, clientStatus);
}

TEST(Ipc, SendToItselfReportsRecipientIsSenderWithoutBlocking)
{
    Rig rig;
    FnPort client("client", askMyself, 3);
    rig.add(client);
    clientStatus = ipc::Message::RECIPIENT_NOT_FOUND;

    rig.scheduler.run();

    CHECK_EQUAL(ipc::Message::RECIPIENT_IS_SENDER, clientStatus);
}

TEST(Ipc, AClientCanAskTheSameServerManyTimes)
{
    Rig rig;
    FnPort server("server", serve, 5), client("client", askInTurns, 3);
    rig.add(server);
    rig.add(client);
    serverId = server.getId();

    rig.scheduler.run();

    CHECK_EQUAL(2, lastType);
    CHECK_EQUAL(5, clientStatus);
    CHECK_EQUAL(5, secondStatus);
}

TEST(Ipc, APortWaitingForAResponseDoesNotTakeAMessageThatCameMeanwhile)
{
    Rig rig;
    FnPort client("client", askThenReceive, 6), server("server", serveAfterTheGo, 5),
        other("other", askTheBlockedPort, 4);
    rig.add(client);
    rig.add(server);
    rig.add(other);
    serverId = server.getId();
    clientId = client.getId();
    closerHook = checkNobodyRanYet;

    rig.scheduler.run();

    CHECK(blockedEarly);
    CHECK(traceIs("1barc"));
    CHECK_EQUAL(3, clientStatus);
}

TEST(Ipc, TryReceiveTakesAWaitingMessageAndDoesNotWaitWhenThereIsNone)
{
    ipc::SystemBusStatic<4> bus;
    FnPort port("port", rememberCurrentPort, 1);
    bus.add(port);
    ipc::Message message{}, other{};
    ipc::Message* taken = nullptr;

    CHECK(not port.tryReceive(&taken));

    ipc::SystemBus::send(&message, port.getId());
    CHECK(port.tryReceive(&taken));
    POINTERS_EQUAL(&message, taken);
    CHECK(not port.tryReceive(&taken));
}

TEST(Ipc, TellsWhichPortIsRunning)
{
    Rig rig;
    FnPort port("port", rememberCurrentPort, 3);
    rig.add(port);

    POINTERS_EQUAL(nullptr, ipc::SystemBus::getCurrentPort());

    rig.scheduler.run();

    POINTERS_EQUAL(&port, currentPort);
}

TEST(Ipc, ACurrentPortIsNullInAFiberThatIsNotAPort)
{
    Rig rig;
    closerHook = []{ currentPortOfFiber = ipc::SystemBus::getCurrentPort(); mark('c'); };

    rig.scheduler.run();

    CHECK(traceIs("c"));
    POINTERS_EQUAL(nullptr, currentPortOfFiber);
}
