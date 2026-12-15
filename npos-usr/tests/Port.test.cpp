#include <type_traits>

#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/sys/lookup/Lookup.hpp>
#include <libnpos/usr/Port.hpp>
#include <libnpos/usr/Service.hpp>
#include <libnpos/usr/Status.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::usr;

namespace
{
    constexpr kernel::ipc::Message::Type PING = 4001;
    constexpr kernel::ipc::Message::Type OTHER = 4002;
    constexpr kernel::ipc::PortId USR_PORT = 1;

    class FakeTickSource : public kernel::TickSource
    {
    public:
        kernel::Tick getTick() override { return current++; }

    private:
        kernel::Tick current = 0;
    };

    class PingService : public Service
    {
    public:
        explicit PingService(etl::string_view name, kernel::ipc::Message::Status answer)
            : Service(name), answer(answer)
        {
        }

        bool accepts(kernel::ipc::Message::Type type) const override { return type == PING; }

        void onRequest(kernel::ipc::Message& message) override
        {
            ++requests;
            lastSender = message.sender;
            message.output.status = answer;
        }

        kernel::ipc::Message::Status answer;
        unsigned requests = 0;
        kernel::ipc::PortId lastSender = kernel::ipc::NULL_PORT;
    };

    // A Lookup, the usr port of the test, and a port that runs the function of the test. The function can't
    // use CHECKs, it writes the results to variables.
    class Rig
    {
    public:
        // Ports: lookup 0, usr 1, runner 2, watchdog 3.
        Rig()
        {
            sys::lookup::api::lookupPort = kernel::ipc::NULL_PORT;
        }

        template<typename Body>
        void run(Body&& body)
        {
            using Callable = std::remove_reference_t<Body>;

            Runner runner(&Rig::invoke<Callable>, &body);
            Watchdog watchdog;

            kernel::ipc::SystemBusStatic<4> bus;
            bus.add(lookup);
            bus.add(services);
            bus.add(runner);
            bus.add(watchdog);
            bus.makeActive();

            kernel::nps::SchedulerStatic<4> scheduler(tickSource);
            scheduler.add(lookup);
            scheduler.add(services);
            scheduler.add(runner);
            scheduler.add(watchdog);
            scheduler.run();

            finished = runner.finished;
        }

        // Sends a PING-like message of the given type to the object of the usr port.
        static kernel::ipc::Message::Status ask(kernel::ipc::Oid target, kernel::ipc::Message::Type type)
        {
            kernel::ipc::Message message{};
            message.type = type;
            message.input.link.target = target;

            kernel::ipc::SystemBus::getCurrentPort()->send(message, target.port);
            return message.output.status;
        }

        bool finished = false;

        usr::PortStatic<2048, 4, 2> services{"services", 5};

    private:
        template<typename Callable>
        static void invoke(void* context)
        {
            (*static_cast<Callable*>(context))();
        }

        class Runner : public kernel::ipc::PortStatic<4096, 2>
        {
        public:
            Runner(void (*body)(void*), void* context)
                : PortStatic("runner", 1), body(body), context(context)
            {
            }

            void process() override
            {
                body(context);
                finished = true;
                kernel::nps::Scheduler::stop();
            }

            bool finished = false;

        private:
            void (*body)(void*);
            void* context;
        };

        class Watchdog : public kernel::ipc::PortStatic<512, 2>
        {
        public:
            Watchdog() : PortStatic("watchdog", 30) {}

            void process() override
            {
                kernel::nps::Scheduler::sleep(50000);
                kernel::nps::Scheduler::stop();
            }
        };

        FakeTickSource tickSource;
        sys::lookup::LookupStatic<512, 8, 8> lookup{10};
    };
}

TEST_GROUP(UsrPort)
{
    Rig rig;
    PingService first{"/svc/first", 11};
    PingService second{"/svc/second", 22};

    void setup() override
    {
        rig.services.add(first);
        rig.services.add(second);
    }
};

TEST(UsrPort, RefusesServicesWhenFull)
{
    usr::PortStatic<256, 2, 1> small("small");
    PingService extra{"/svc/extra", 0};

    CHECK(small.add(first));
    CHECK(not small.add(extra));
}

TEST(UsrPort, PublishesTheNamesOfTheServices)
{
    kernel::ipc::Oid firstOid = kernel::ipc::NULL_OID, secondOid = kernel::ipc::NULL_OID;
    sys::lookup::msg::Status firstStatus = sys::lookup::msg::NOT_FOUND, secondStatus = sys::lookup::msg::NOT_FOUND;
    sys::lookup::msg::Status missing = sys::lookup::msg::SUCCESS;

    rig.run([&] {
        kernel::ipc::Oid none = kernel::ipc::NULL_OID;
        firstStatus = sys::lookup::api::findDevice("/svc/first", firstOid);
        secondStatus = sys::lookup::api::findDevice("/svc/second", secondOid);
        missing = sys::lookup::api::findDevice("/svc/none", none);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(sys::lookup::msg::SUCCESS, firstStatus);
    CHECK_EQUAL(sys::lookup::msg::SUCCESS, secondStatus);
    CHECK_EQUAL(sys::lookup::msg::NOT_FOUND, missing);
    CHECK((kernel::ipc::Oid{USR_PORT, 0} == firstOid));
    CHECK((kernel::ipc::Oid{USR_PORT, 1} == secondOid));
    CHECK((firstOid == first.getOid()));
}

TEST(UsrPort, ARequestReachesTheServiceTheTargetPointsTo)
{
    kernel::ipc::Message::Status toFirst = 0, toSecond = 0;

    rig.run([&] {
        toFirst = Rig::ask({USR_PORT, 0}, PING);
        toSecond = Rig::ask({USR_PORT, 1}, PING);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(11, toFirst);
    CHECK_EQUAL(22, toSecond);
    CHECK_EQUAL(1, first.requests);
    CHECK_EQUAL(1, second.requests);
    CHECK_EQUAL(2, first.lastSender);
}

TEST(UsrPort, AMessageTheServiceDoesNotAcceptIsNotSupported)
{
    kernel::ipc::Message::Status status = 0;

    rig.run([&] { status = Rig::ask({USR_PORT, 0}, OTHER); });

    CHECK_EQUAL(Status::NOT_SUPPORTED, status);
    CHECK_EQUAL(0, first.requests);
}

TEST(UsrPort, ARequestToAServiceThatDoesNotExistHasNoService)
{
    kernel::ipc::Message::Status status = 0, nullTarget = 0;

    rig.run([&] {
        status = Rig::ask({USR_PORT, 5}, PING);

        kernel::ipc::Message message{};
        message.type = PING;
        message.input.link.target = kernel::ipc::NULL_OID;
        kernel::ipc::SystemBus::getCurrentPort()->send(message, USR_PORT);
        nullTarget = message.output.status;
    });

    CHECK_EQUAL(Status::NO_SERVICE, status);
    CHECK_EQUAL(Status::NO_SERVICE, nullTarget);
    CHECK_EQUAL(0, first.requests + second.requests);
}

TEST(UsrPort, ServicesNeedNoOpenBeforeARequest)
{
    kernel::ipc::Message::Status status = 0;

    rig.run([&] { status = Rig::ask({USR_PORT, 1}, PING); });

    CHECK_EQUAL(22, status);
}

TEST_GROUP(ServiceName)
{
};

TEST(ServiceName, NeedsTheOidBeforeItCanBeRegistered)
{
    PingService service{"/svc/alone", 0};

    CHECK(not service.registerName());
    CHECK((kernel::ipc::NULL_OID == service.getOid()));
}
