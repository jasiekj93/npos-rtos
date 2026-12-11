#include "mock/RamFlash.hpp"

#include <cstring>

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

// The whole way: fs::file / fs::dir functions of a client -> Lookup -> littlefs port on a RAM flash.
namespace
{
    class FakeTickSource : public TickSource
    {
    public:
        Tick getTick() override { return current++; }

    private:
        Tick current = 0;
    };

    struct Results
    {
        fs::Status created = fs::IO_ERROR;
        fs::Status written = fs::IO_ERROR;
        fs::Status closed = fs::IO_ERROR;
        fs::Status reopened = fs::IO_ERROR;
        fs::Status readStatus = fs::IO_ERROR;
        size_t bytesRead = 0;
        char text[16] = {};
        bool fileHandleCleared = false;

        fs::Status missing = fs::SUCCESS;
        fs::Status outside = fs::SUCCESS;

        fs::Status madeDir = fs::IO_ERROR;
        fs::Status openedDir = fs::IO_ERROR;
        fs::Status firstEntry = fs::IO_ERROR;
        fs::Info entry;
        fs::Status lastEntry = fs::IO_ERROR;
        fs::Status closedDir = fs::IO_ERROR;
        bool dirHandleCleared = false;

        fs::Status removedFile = fs::IO_ERROR;
        fs::Status removedDir = fs::IO_ERROR;
        fs::Status removedTwice = fs::SUCCESS;
    };

    Results results;

    class Client : public ipc::PortStatic<2048, 2>
    {
    public:
        using PortStatic::PortStatic;

        void process() override
        {
            fs::File file;
            const uint8_t text[] = {'h', 'e', 'l', 'l', 'o'};

            results.created = fs::file::open(file, "/ram/a.txt", static_cast<fs::Flags>(fs::READ_WRITE | fs::CREATE));
            results.written = fs::file::write(file, text);
            results.closed = fs::file::close(file);
            results.fileHandleCleared = (file == ipc::NULL_OID);

            results.reopened = fs::file::open(file, "/ram/a.txt", fs::READ_ONLY);
            results.readStatus = fs::file::read(file, etl::span<uint8_t>(reinterpret_cast<uint8_t*>(results.text), 15),
                15, results.bytesRead);
            fs::file::close(file);

            results.missing = fs::file::open(file, "/ram/missing.txt", fs::READ_ONLY);
            results.outside = fs::file::open(file, "/etc/a.txt", fs::READ_ONLY);

            fs::Dir dir;
            fs::Info info;
            results.madeDir = fs::dir::make("/ram/dir");
            results.openedDir = fs::dir::open(dir, "/ram/dir");
            results.firstEntry = fs::dir::read(dir, results.entry);
            results.lastEntry = fs::dir::read(dir, info);
            results.closedDir = fs::dir::close(dir);
            results.dirHandleCleared = (dir == ipc::NULL_OID);

            results.removedFile = fs::file::remove("/ram/a.txt");
            results.removedDir = fs::dir::remove("/ram/dir");
            results.removedTwice = fs::file::remove("/ram/a.txt");

            nps::Scheduler::stop();
        }
    };

    // The directory is empty, so the first read has nothing, make a file in it before.
    class ClientWithEntry : public ipc::PortStatic<2048, 2>
    {
    public:
        using PortStatic::PortStatic;

        void process() override
        {
            fs::File file;
            fs::Dir dir;

            fs::dir::make("/ram/dir");
            fs::file::open(file, "/ram/dir/inside.txt", static_cast<fs::Flags>(fs::WRITE_ONLY | fs::CREATE));
            fs::file::close(file);

            results.openedDir = fs::dir::open(dir, "/ram/dir");
            results.firstEntry = fs::dir::read(dir, results.entry);
            results.lastEntry = fs::dir::read(dir, results.entry);
            fs::dir::close(dir);

            nps::Scheduler::stop();
        }
    };
}

TEST_GROUP(LittlefsApi)
{
    FakeTickSource tickSource;
    mock::RamFlash flash;

    void setup() override
    {
        lookup::api::lookupPort = ipc::NULL_PORT;
        results = Results{};
    }
};

// Ports: lookup 0, filesystem 1, client 2. The client has the lowest priority, so the filesystem
// is mounted and registered when it asks.
TEST(LittlefsApi, ClientUsesFilesAndDirectoriesThroughTheApi)
{
    lookup::LookupStatic<512, 4, 4> lookup(5);
    littlefs::PortStatic<4096, 2, 2, 2> filesystem("fs", flash, nullptr, "/ram", 4);
    Client client("client", 1);

    ipc::SystemBusStatic<3> bus;
    bus.add(lookup);
    bus.add(filesystem);
    bus.add(client);
    bus.makeActive();

    nps::SchedulerStatic<3> scheduler(tickSource);
    scheduler.add(lookup);
    scheduler.add(filesystem);
    scheduler.add(client);
    scheduler.run();

    CHECK_EQUAL(fs::SUCCESS, results.created);
    CHECK_EQUAL(fs::SUCCESS, results.written);
    CHECK_EQUAL(fs::SUCCESS, results.closed);
    CHECK(results.fileHandleCleared);

    CHECK_EQUAL(fs::SUCCESS, results.reopened);
    CHECK_EQUAL(fs::SUCCESS, results.readStatus);
    CHECK_EQUAL(5, results.bytesRead);
    STRCMP_EQUAL("hello", results.text);

    CHECK_EQUAL(fs::NO_ENTRY, results.missing);
    // The Lookup knows no filesystem for "/etc".
    CHECK_EQUAL(fs::NO_ENTRY, results.outside);

    CHECK_EQUAL(fs::SUCCESS, results.madeDir);
    CHECK_EQUAL(fs::SUCCESS, results.openedDir);
    CHECK_EQUAL(fs::END_OF_DIRECTORY, results.firstEntry);
    CHECK_EQUAL(fs::END_OF_DIRECTORY, results.lastEntry);
    CHECK_EQUAL(fs::SUCCESS, results.closedDir);
    CHECK(results.dirHandleCleared);

    CHECK_EQUAL(fs::SUCCESS, results.removedFile);
    CHECK_EQUAL(fs::SUCCESS, results.removedDir);
    CHECK_EQUAL(fs::NO_ENTRY, results.removedTwice);
}

TEST(LittlefsApi, ClientReadsTheEntriesOfADirectory)
{
    lookup::LookupStatic<512, 4, 4> lookup(5);
    littlefs::PortStatic<4096, 2, 2, 2> filesystem("fs", flash, nullptr, "/ram", 4);
    ClientWithEntry client("client", 1);

    ipc::SystemBusStatic<3> bus;
    bus.add(lookup);
    bus.add(filesystem);
    bus.add(client);
    bus.makeActive();

    nps::SchedulerStatic<3> scheduler(tickSource);
    scheduler.add(lookup);
    scheduler.add(filesystem);
    scheduler.add(client);
    scheduler.run();

    CHECK_EQUAL(fs::SUCCESS, results.openedDir);
    CHECK_EQUAL(fs::SUCCESS, results.firstEntry);
    STRCMP_EQUAL("inside.txt", results.entry.path.c_str());
    CHECK_EQUAL(fs::Info::FILE, results.entry.type);
    CHECK_EQUAL(fs::END_OF_DIRECTORY, results.lastEntry);
}
