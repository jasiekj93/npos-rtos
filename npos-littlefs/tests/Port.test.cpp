#include "mock/FakeICache.hpp"
#include "mock/RamFlash.hpp"

#include <libnpos/littlefs/Port.hpp>
#include <libnpos/sys/fs/Api.hpp>
#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/sys/lookup/Lookup.hpp>
#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::kernel;
using namespace npos::sys;

namespace
{
    constexpr size_t STACK = 4096;
    constexpr size_t FILES = 2;

    using FilesystemPort = littlefs::PortStatic<STACK, 2, FILES>;

    ipc::Oid opened;
    fs::Status openedStatus = fs::SUCCESS;
}

TEST_GROUP(LittlefsPort)
{
    mock::RamFlash flash;
    mock::FakeICache icache;
    FilesystemPort port{"fs", flash, &icache, "/ram", 4};

    void setup() override
    {
        port.setId(2);
    }

    fs::Status open(etl::string_view path, uint32_t flags, ipc::PortId sender = 3)
    {
        fs::msg::file::Open request(path, static_cast<fs::Flags>(flags));
        request.sender = sender;
        port.handle(request);
        opened = request.getFile();
        return request.getStatus();
    }
};

TEST(LittlefsPort, FormatsAnEmptyFlashOnMount)
{
    CHECK(not port.isMounted());

    CHECK(port.mount());

    CHECK(port.isMounted());
    CHECK_EQUAL(1, icache.initCount);
}

TEST(LittlefsPort, MountsAFlashThatHoldsAFilesystemWithoutFormattingIt)
{
    port.mount();
    auto erasesAfterFormat = flash.eraseCount;
    CHECK(erasesAfterFormat > 0);

    FilesystemPort second{"fs2", flash, nullptr, "/", 1};

    CHECK(second.mount());
    CHECK_EQUAL(erasesAfterFormat, flash.eraseCount);
}

TEST(LittlefsPort, RefusesRequestsBeforeMounting)
{
    CHECK_EQUAL(fs::IO_ERROR, open("/ram/a.txt", fs::READ_WRITE | fs::CREATE));
}

TEST(LittlefsPort, OpensAFileOfThisPortAndTakesTheMountPathOff)
{
    port.mount();

    // Without taking "/ram" off, littlefs would look for the file in a directory that does not exist.
    CHECK_EQUAL(fs::SUCCESS, open("/ram/a.txt", fs::READ_WRITE | fs::CREATE));

    CHECK((ipc::Oid{2, 0} == opened));
}

TEST(LittlefsPort, GivesTheNextSlotToTheNextFileAndRunsOutOfThem)
{
    port.mount();

    CHECK_EQUAL(fs::SUCCESS, open("/ram/a.txt", fs::READ_WRITE | fs::CREATE));
    CHECK_EQUAL(0, opened.object);
    CHECK_EQUAL(fs::SUCCESS, open("/ram/b.txt", fs::READ_WRITE | fs::CREATE));
    CHECK_EQUAL(1, opened.object);

    CHECK_EQUAL(fs::NO_MEMORY, open("/ram/c.txt", fs::READ_WRITE | fs::CREATE));
}

TEST(LittlefsPort, FailsToOpenAMissingFileWithoutCreate)
{
    port.mount();

    CHECK_EQUAL(fs::NO_ENTRY, open("/ram/missing.txt", fs::READ_ONLY));
}

TEST(LittlefsPort, RefusesPathsOutsideTheMountPath)
{
    port.mount();

    CHECK_EQUAL(fs::NO_ENTRY, open("/etc/a.txt", fs::READ_WRITE | fs::CREATE));
    // "/ramdisk" only starts like "/ram", it is not under it.
    CHECK_EQUAL(fs::NO_ENTRY, open("/ramdisk/a.txt", fs::READ_WRITE | fs::CREATE));
    CHECK_EQUAL(fs::NO_ENTRY, open("/ra", fs::READ_WRITE | fs::CREATE));
}

TEST(LittlefsPort, OpeningTheMountPathItselfIsADirectory)
{
    port.mount();

    CHECK_EQUAL(fs::IS_A_DIRECTORY, open("/ram", fs::READ_ONLY));
}

TEST(LittlefsPort, RefusesTooLongPaths)
{
    port.mount();

    etl::string<MAX_PATH_LENGTH + 8> path("/ram/");
    path.append(MAX_PATH_LENGTH + 1, 'a');

    CHECK_EQUAL(fs::INVALID_PARAMETER, open(path, fs::READ_ONLY));
}

TEST(LittlefsPort, RootFilesystemTakesNothingOff)
{
    FilesystemPort root{"root", flash, nullptr, "/", 1};
    root.setId(2);
    root.mount();

    fs::msg::file::Open request("/a.txt", static_cast<fs::Flags>(fs::READ_WRITE | fs::CREATE));
    root.handle(request);

    CHECK_EQUAL(fs::SUCCESS, request.getStatus());
}

TEST(LittlefsPort, DoesNotSupportOtherRequests)
{
    port.mount();

    ipc::Message message{};
    message.type = 0x7FFF;
    port.handle(message);

    CHECK_EQUAL(ipc::Message::MESSAGE_NOT_SUPPORTED, message.output.status);
}

// Ports: lookup 0, filesystem 1, client 2. The client has the lowest priority, so the filesystem is
// mounted and registered when it asks.
namespace
{
    struct FakeTickSource : public TickSource
    {
        Tick getTick() override { return current++; }
        Tick current = 0;
    };

    class Client : public ipc::PortStatic<2048, 2>
    {
    public:
        using PortStatic::PortStatic;

        void process() override
        {
            results.created = fs::file::open("/ram/a.txt", static_cast<fs::Flags>(fs::READ_WRITE | fs::CREATE),
                results.createdStatus);
            results.missing = fs::file::open("/ram/missing.txt", fs::READ_ONLY, results.missingStatus);
            results.outside = fs::file::open("/etc/a.txt", fs::READ_ONLY, results.outsideStatus);

            nps::Scheduler::stop();
        }

        struct Results
        {
            etl::optional<ipc::Oid> created;
            etl::optional<ipc::Oid> missing;
            etl::optional<ipc::Oid> outside;
            fs::Status createdStatus = fs::IO_ERROR;
            fs::Status missingStatus = fs::SUCCESS;
            fs::Status outsideStatus = fs::SUCCESS;
        };

        Results results;
    };
}

TEST(LittlefsPort, IsFoundByTheLookupAndOpensFilesForAClient)
{
    FakeTickSource tickSource;
    sys::lookup::api::lookupPort = ipc::NULL_PORT;

    sys::lookup::LookupStatic<512, 4, 4> lookup(5);
    Client client("client", 1);

    ipc::SystemBusStatic<3> bus;
    bus.add(lookup);
    bus.add(port);
    bus.add(client);
    bus.makeActive();

    nps::SchedulerStatic<3> scheduler(tickSource);
    scheduler.add(lookup);
    scheduler.add(port);
    scheduler.add(client);
    scheduler.run();

    CHECK(client.results.created.has_value());
    CHECK_EQUAL(1, client.results.created.value().port);
    CHECK_EQUAL(fs::SUCCESS, client.results.createdStatus);

    CHECK(not client.results.missing.has_value());
    CHECK_EQUAL(fs::NO_ENTRY, client.results.missingStatus);

    // The Lookup knows no filesystem for "/etc", so there was no request to the filesystem.
    CHECK(not client.results.outside.has_value());
}
