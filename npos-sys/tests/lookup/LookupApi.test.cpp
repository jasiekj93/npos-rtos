#include <libnpos/sys/lookup/Lookup.hpp>
#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos::kernel;
using namespace npos::sys::lookup;

namespace
{
    class FakeTickSource : public TickSource
    {
    public:
        Tick getTick() override { return current++; }

    private:
        Tick current = 0;
    };

    using BasePort = ipc::PortStatic<512, 2>;

    // Everything the fibers learned. It is checked after run(), CHECKs can't be used on the stacks of fibers.
    struct Results
    {
        msg::Status rootRegistered = msg::UNKNOWN_REQUEST;
        msg::Status ramRegistered = msg::UNKNOWN_REQUEST;
        msg::Status uart0Registered = msg::UNKNOWN_REQUEST;
        msg::Status uart1Registered = msg::UNKNOWN_REQUEST;
        ipc::PortId lookupPortInRegistration = ipc::NULL_PORT;

        msg::Status uart1Found = msg::UNKNOWN_REQUEST;
        ipc::Oid uart1 = ipc::NULL_OID;
        msg::Status unknownDeviceFound = msg::SUCCESS;
        msg::Status ramFileFound = msg::UNKNOWN_REQUEST;
        ipc::Oid ramFile = ipc::NULL_OID;
        msg::Status etcFileFound = msg::UNKNOWN_REQUEST;
        ipc::Oid etcFile = ipc::NULL_OID;
        msg::Status secondRoot = msg::UNKNOWN_REQUEST;

        msg::Status driverNameFound = msg::UNKNOWN_REQUEST;
        etl::string<64> driverName;
        msg::Status ramNameFound = msg::UNKNOWN_REQUEST;
        etl::string<64> ramName;
        msg::Status clientNameFound = msg::SUCCESS;
        etl::string<4> tooShort;
        msg::Status tooShortFound = msg::UNKNOWN_REQUEST;
    };

    Results results;

    // Port that answers every request, it is only to be found.
    class Server : public BasePort
    {
    public:
        using BasePort::BasePort;

    protected:
        void serve()
        {
            for(;;)
            {
                ipc::Message* request = nullptr;
                receive(&request);
                respond(request);
            }
        }
    };

    class Filesystem : public Server
    {
    public:
        Filesystem(const char* name, const char* path, msg::Status& status, Priority priority)
            : Server(name, priority), path(path), status(status)
        {
        }

        void process() override
        {
            status = api::registerPath(path);
            results.lookupPortInRegistration = api::lookupPort;
            serve();
        }

    private:
        const char* path;
        msg::Status& status;
    };

    class Driver : public Server
    {
    public:
        using Server::Server;

        void process() override
        {
            results.uart0Registered = api::registerDevice("uart0", 1);
            results.uart1Registered = api::registerDevice("uart1", 2);
            serve();
        }
    };

    class Client : public BasePort
    {
    public:
        using BasePort::BasePort;

        void process() override
        {
            results.uart1Found = api::findDevice("uart1", results.uart1);

            ipc::Oid unknown = ipc::NULL_OID;
            results.unknownDeviceFound = api::findDevice("uart9", unknown);

            results.ramFileFound = api::findPath("/ram/file.txt", results.ramFile);
            results.etcFileFound = api::findPath("/etc/file.txt", results.etcFile);
            results.secondRoot = api::registerPath("/");

            // The ports are 0 lookup, 1 root, 2 ram, 3 driver, 4 this client.
            results.driverNameFound = api::findName(3, results.driverName);
            results.ramNameFound = api::findName(2, results.ramName);
            results.clientNameFound = api::findName(4, results.ramName);
            results.tooShortFound = api::findName(3, results.tooShort);

            nps::Scheduler::stop();
        }
    };

    class UnavailableClient : public BasePort
    {
    public:
        using BasePort::BasePort;

        void process() override
        {
            ipc::Oid oid = ipc::NULL_OID;
            results.uart1Found = api::findDevice("uart1", oid);
            nps::Scheduler::stop();
        }
    };

    void notAPort(void*)
    {
        results.uart1Found = api::registerDevice("uart1");
        nps::Scheduler::stop();
    }
}

TEST_GROUP(LookupApi)
{
    FakeTickSource tickSource;

    void setup() override
    {
        api::lookupPort = ipc::NULL_PORT;
        results = Results{};
    }
};

// Ports are added to the bus in this order, so their ids are 0 to 4. The Lookup has the highest priority,
// the client the lowest, so all registrations are done before the client asks.
TEST(LookupApi, PortsRegisterThemselvesAndTheClientFindsThem)
{
    LookupStatic<512, 4, 8> lookup(5);
    Filesystem root("root", "/", results.rootRegistered, 4);
    Filesystem ram("ram", "/ram", results.ramRegistered, 4);
    Driver driver("driver", 3);
    Client client("client", 1);

    ipc::SystemBusStatic<5> bus;
    bus.add(lookup);
    bus.add(root);
    bus.add(ram);
    bus.add(driver);
    bus.add(client);
    bus.makeActive();

    nps::SchedulerStatic<5> scheduler(tickSource);
    scheduler.add(lookup);
    scheduler.add(root);
    scheduler.add(ram);
    scheduler.add(driver);
    scheduler.add(client);
    scheduler.run();

    CHECK_EQUAL(0, api::lookupPort);
    CHECK_EQUAL(0, results.lookupPortInRegistration);   // set before the first port registered

    CHECK_EQUAL(msg::SUCCESS, results.rootRegistered);
    CHECK_EQUAL(msg::SUCCESS, results.ramRegistered);
    CHECK_EQUAL(msg::SUCCESS, results.uart0Registered);
    CHECK_EQUAL(msg::SUCCESS, results.uart1Registered);

    CHECK_EQUAL(msg::SUCCESS, results.uart1Found);
    CHECK((ipc::Oid{3, 2} == results.uart1));
    CHECK_EQUAL(msg::NOT_FOUND, results.unknownDeviceFound);

    CHECK_EQUAL(msg::SUCCESS, results.ramFileFound);
    CHECK_EQUAL(2, results.ramFile.port);

    CHECK_EQUAL(msg::SUCCESS, results.etcFileFound);
    CHECK_EQUAL(1, results.etcFile.port);

    CHECK_EQUAL(msg::ALREADY_EXISTS, results.secondRoot);

    CHECK_EQUAL(msg::SUCCESS, results.driverNameFound);
    STRCMP_EQUAL("uart0", results.driverName.c_str());
    CHECK_EQUAL(msg::SUCCESS, results.ramNameFound);
    STRCMP_EQUAL("/ram", results.ramName.c_str());
    CHECK_EQUAL(msg::NOT_FOUND, results.clientNameFound);
    CHECK_EQUAL(msg::NO_MEMORY, results.tooShortFound);
}

TEST(LookupApi, ReportsThatTheLookupDoesNotRun)
{
    UnavailableClient client("client", 1);

    ipc::SystemBusStatic<1> bus;
    bus.add(client);
    bus.makeActive();

    nps::SchedulerStatic<1> scheduler(tickSource);
    scheduler.add(client);
    scheduler.run();

    CHECK_EQUAL(msg::LOOKUP_UNAVAILABLE, results.uart1Found);
}

TEST(LookupApi, RefusesAFiberThatIsNotAPort)
{
    ipc::SystemBusStatic<1> bus;
    bus.makeActive();

    nps::FiberStatic<512> fiber("plain", notAPort, nullptr, 1);

    nps::SchedulerStatic<1> scheduler(tickSource);
    scheduler.add(fiber);
    scheduler.run();

    CHECK_EQUAL(msg::CALLER_NOT_A_PORT, results.uart1Found);
}
