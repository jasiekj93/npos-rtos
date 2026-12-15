#include <cstring>

#include <libnpos/sys/fs/Api.hpp>
#include <libnpos/sys/fs/msg/file/Open.hpp>
#include <libnpos/sys/fs/msg/file/Close.hpp>
#include <libnpos/sys/fs/msg/file/Read.hpp>
#include <libnpos/sys/fs/msg/file/Write.hpp>
#include <libnpos/sys/fs/msg/file/Remove.hpp>
#include <libnpos/sys/fs/msg/dir/Open.hpp>
#include <libnpos/sys/fs/msg/dir/Close.hpp>
#include <libnpos/sys/fs/msg/dir/Read.hpp>
#include <libnpos/sys/fs/msg/dir/Make.hpp>
#include <libnpos/sys/fs/msg/dir/Remove.hpp>
#include <libnpos/sys/fs/msg/Rename.hpp>
#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/sys/lookup/Lookup.hpp>
#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos::kernel;
using namespace npos::sys;

// The fs::file and fs::dir functions against a fake filesystem that notes what it gets.
// The fibers can't use CHECKs, so the test looks at the notes after run().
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

    constexpr ipc::ObjectId FILE_OBJECT = 7;

    struct Notes
    {
        size_t requests = 0;
        ipc::Message::Type lastType = 0;
        etl::string<32> lastPath;
        etl::string<32> lastNewPath;
        fs::Flags lastFlags = fs::READ_ONLY;
        ipc::Oid lastTarget = ipc::NULL_OID;
        etl::string<16> lastData;
        size_t lastReadLength = 0;
    };

    Notes notes;

    // What the fake filesystem answers with.
    fs::Status answer = fs::SUCCESS;

    class Filesystem : public BasePort
    {
    public:
        Filesystem(const char* name, const char* mountPath, Priority priority)
            : BasePort(name, priority), mountPath(mountPath)
        {
        }

        void process() override
        {
            lookup::api::registerPath(mountPath);

            for(;;)
            {
                ipc::Message* message = nullptr;
                receive(&message);

                ++notes.requests;
                notes.lastType = message->type;

                // Paths come as the data of the input, the oids as the link target.
                if(message->type == fs::msg::FILE_OPEN or message->type == fs::msg::DIR_OPEN
                    or message->type == fs::msg::FILE_REMOVE or message->type == fs::msg::DIR_MAKE
                    or message->type == fs::msg::DIR_REMOVE)
                {
                    notes.lastPath.assign(reinterpret_cast<const char*>(message->input.data), message->input.size);
                }

                if(message->type == fs::msg::RENAME)
                {
                    auto& request = static_cast<fs::msg::Rename&>(*message);
                    notes.lastPath.assign(request.getOldPath().data(), request.getOldPath().size());
                    notes.lastNewPath.assign(request.getNewPath().data(), request.getNewPath().size());
                }

                notes.lastTarget = message->input.link.target;
                notes.lastFlags = static_cast<fs::Flags>(message->input.open.flags);
                notes.lastReadLength = message->input.readWrite.length;

                if(message->type == fs::msg::FILE_WRITE)
                    notes.lastData.assign(reinterpret_cast<const char*>(message->input.data), message->input.size);

                message->output.status = answer;

                if(answer == fs::SUCCESS)
                    fill(*message);

                respond(message);
            }
        }

    private:
        void fill(ipc::Message& message)
        {
            switch(message.type)
            {
                case fs::msg::FILE_OPEN:
                case fs::msg::DIR_OPEN:
                    message.output.open.opened = {getId(), FILE_OBJECT};
                    break;

                case fs::msg::FILE_READ:
                    std::memcpy(message.output.data, "abc", 3);
                    message.output.readWrite.length = 3;
                    break;

                case fs::msg::FILE_WRITE:
                    message.output.readWrite.length = message.input.size;
                    break;

                case fs::msg::DIR_READ:
                {
                    auto& info = *reinterpret_cast<fs::Info*>(message.output.data);
                    info.path = "entry";
                    info.size = 42;
                    info.type = fs::Info::DIRECTORY;
                    break;
                }

                default:
                    break;
            }
        }

        const char* mountPath;
    };

    using Body = void (*)();

    class Client : public BasePort
    {
    public:
        Client(const char* name, Body body, Priority priority) : BasePort(name, priority), body(body) {}

        void process() override
        {
            body();
            nps::Scheduler::stop();
        }

    private:
        Body body;
    };

    struct Results
    {
        fs::Status status = fs::IO_ERROR;
        fs::Status second = fs::IO_ERROR;
        fs::File file = ipc::NULL_OID;
        fs::Dir dir = ipc::NULL_OID;
        size_t length = 99;
        fs::Info info;
        char buffer[8] = {};
    };

    Results results;

    // Port ids: lookup 0, filesystem 1, client 2. The client has the lowest priority, so the filesystem is
    // mounted when it asks.
    void runScenario(Body body, bool withFilesystem = true)
    {
        FakeTickSource tickSource;
        lookup::LookupStatic<512, 4, 4> lookup(5);
        Filesystem root("root", "/", 4);
        Filesystem ram("ram", "/ram", 4);
        Client client("client", body, 1);

        ipc::SystemBusStatic<4> bus;
        nps::SchedulerStatic<4> scheduler(tickSource);

        bus.add(lookup);
        scheduler.add(lookup);

        if(withFilesystem)
        {
            bus.add(root);
            bus.add(ram);
            scheduler.add(root);
            scheduler.add(ram);
        }

        bus.add(client);
        scheduler.add(client);

        bus.makeActive();
        scheduler.run();
    }

    constexpr ipc::PortId ROOT = 1;
    constexpr ipc::PortId RAM = 2;
}

TEST_GROUP(FsApi)
{
    void setup() override
    {
        lookup::api::lookupPort = ipc::NULL_PORT;
        notes = Notes{};
        answer = fs::SUCCESS;
        results = Results{};
    }
};

TEST(FsApi, OpensAFileInTheFilesystemWithTheLongestMountPathAndGivesItTheWholePath)
{
    runScenario([]
    {
        results.status = fs::file::open(results.file, "/ram/b.txt", static_cast<fs::Flags>(fs::READ_WRITE | fs::CREATE));
    });

    CHECK_EQUAL(fs::SUCCESS, results.status);
    CHECK((ipc::Oid{RAM, FILE_OBJECT} == results.file));

    CHECK_EQUAL(1, notes.requests);
    CHECK_EQUAL(fs::msg::FILE_OPEN, notes.lastType);
    STRCMP_EQUAL("/ram/b.txt", notes.lastPath.c_str());
    CHECK_EQUAL(fs::READ_WRITE | fs::CREATE, notes.lastFlags);
}

TEST(FsApi, OpensAFileOutsideTheMountPathsInTheRootFilesystem)
{
    runScenario([] { results.status = fs::file::open(results.file, "/etc/a.txt", fs::READ_ONLY); });

    CHECK_EQUAL(fs::SUCCESS, results.status);
    CHECK_EQUAL(ROOT, results.file.port);
}

TEST(FsApi, LeavesTheFileAndReturnsTheStatusWhenTheFilesystemRefuses)
{
    answer = fs::NO_ENTRY;

    runScenario([] { results.status = fs::file::open(results.file, "/ram/missing", fs::READ_ONLY); });

    CHECK_EQUAL(fs::NO_ENTRY, results.status);
    CHECK((ipc::NULL_OID == results.file));
}

TEST(FsApi, ReturnsNoEntryWithoutSendingWhenNoFilesystemCoversThePath)
{
    runScenario([]
    {
        results.status = fs::file::open(results.file, "relative.txt", fs::READ_ONLY);
        results.second = fs::file::remove("relative.txt");
    });

    CHECK_EQUAL(fs::NO_ENTRY, results.status);
    CHECK_EQUAL(fs::NO_ENTRY, results.second);
    CHECK_EQUAL(0, notes.requests);
}

TEST(FsApi, ReturnsNoEntryWhenNoFilesystemIsRegistered)
{
    runScenario([] { results.status = fs::file::open(results.file, "/ram/a.txt", fs::READ_ONLY); }, false);

    CHECK_EQUAL(fs::NO_ENTRY, results.status);
}

TEST(FsApi, ReturnsASystemErrorWhenTheCallerIsNotAPort)
{
    FakeTickSource tickSource;
    ipc::SystemBusStatic<1> bus;
    bus.makeActive();

    nps::FiberStatic<1024> fiber("plain", [](void*)
    {
        results.status = fs::file::open(results.file, "/a.txt", fs::READ_ONLY);
        results.second = fs::dir::make("/dir");
        nps::Scheduler::stop();
    }, nullptr, 1);

    nps::SchedulerStatic<1> scheduler(tickSource);
    scheduler.add(fiber);
    scheduler.run();

    CHECK_EQUAL(fs::SYSTEM_ERROR, results.status);
    CHECK_EQUAL(fs::SYSTEM_ERROR, results.second);
}

TEST(FsApi, ClosesAFileInItsOwnPortAndClearsTheHandle)
{
    runScenario([]
    {
        fs::file::open(results.file, "/ram/a.txt", fs::READ_ONLY);
        results.status = fs::file::close(results.file);
    });

    CHECK_EQUAL(fs::SUCCESS, results.status);
    CHECK_EQUAL(fs::msg::FILE_CLOSE, notes.lastType);
    CHECK((ipc::Oid{RAM, FILE_OBJECT} == notes.lastTarget));
    CHECK((ipc::NULL_OID == results.file));
}

TEST(FsApi, KeepsTheHandleWhenClosingFails)
{
    runScenario([]
    {
        fs::file::open(results.file, "/ram/a.txt", fs::READ_ONLY);
        answer = fs::IO_ERROR;
        results.status = fs::file::close(results.file);
    });

    CHECK_EQUAL(fs::IO_ERROR, results.status);
    CHECK((ipc::Oid{RAM, FILE_OBJECT} == results.file));
}

TEST(FsApi, ReadsIntoTheBufferAndReportsTheLength)
{
    runScenario([]
    {
        fs::file::open(results.file, "/ram/a.txt", fs::READ_ONLY);
        results.status = fs::file::read(results.file,
            etl::span<uint8_t>(reinterpret_cast<uint8_t*>(results.buffer), sizeof(results.buffer)), 5, results.length);
    });

    CHECK_EQUAL(fs::SUCCESS, results.status);
    CHECK_EQUAL(fs::msg::FILE_READ, notes.lastType);
    CHECK_EQUAL(5, notes.lastReadLength);
    CHECK_EQUAL(3, results.length);
    STRCMP_EQUAL("abc", results.buffer);
}

TEST(FsApi, ReadsNothingWhenThePortOfTheFileDoesNotExist)
{
    runScenario([]
    {
        fs::File gone{9, 0};
        results.length = 99;
        results.status = fs::file::read(gone, etl::span<uint8_t>(reinterpret_cast<uint8_t*>(results.buffer), 4), 4,
            results.length);
    });

    CHECK_EQUAL(fs::RECIPIENT_NOT_FOUND, results.status);
    CHECK_EQUAL(0, results.length);
}

TEST(FsApi, WritesTheBuffer)
{
    runScenario([]
    {
        const uint8_t data[] = {'x', 'y', 'z'};

        fs::file::open(results.file, "/ram/a.txt", fs::WRITE_ONLY);
        results.status = fs::file::write(results.file, data);
    });

    CHECK_EQUAL(fs::SUCCESS, results.status);
    CHECK_EQUAL(fs::msg::FILE_WRITE, notes.lastType);
    STRCMP_EQUAL("xyz", notes.lastData.c_str());
}

TEST(FsApi, RemovesAFileInTheFilesystemOfThePath)
{
    runScenario([] { results.status = fs::file::remove("/ram/a.txt"); });

    CHECK_EQUAL(fs::SUCCESS, results.status);
    CHECK_EQUAL(fs::msg::FILE_REMOVE, notes.lastType);
    STRCMP_EQUAL("/ram/a.txt", notes.lastPath.c_str());
}

TEST(FsApi, OpensAndClosesADirectory)
{
    runScenario([]
    {
        results.status = fs::dir::open(results.dir, "/ram/dir");
        results.second = fs::dir::close(results.dir);
    });

    CHECK_EQUAL(fs::SUCCESS, results.status);
    CHECK_EQUAL(fs::SUCCESS, results.second);
    CHECK_EQUAL(fs::msg::DIR_CLOSE, notes.lastType);
    CHECK((ipc::Oid{RAM, FILE_OBJECT} == notes.lastTarget));
    CHECK((ipc::NULL_OID == results.dir));
}

TEST(FsApi, ReadsAnEntryOfADirectory)
{
    runScenario([]
    {
        fs::dir::open(results.dir, "/ram/dir");
        results.status = fs::dir::read(results.dir, results.info);
    });

    CHECK_EQUAL(fs::SUCCESS, results.status);
    STRCMP_EQUAL("entry", results.info.path.c_str());
    CHECK_EQUAL(42, results.info.size);
    CHECK_EQUAL(fs::Info::DIRECTORY, results.info.type);
}

TEST(FsApi, MakesAndRemovesADirectoryInTheFilesystemOfThePath)
{
    runScenario([]
    {
        results.status = fs::dir::make("/dir");
        results.second = fs::dir::remove("/ram/dir");
    });

    CHECK_EQUAL(fs::SUCCESS, results.status);
    CHECK_EQUAL(fs::SUCCESS, results.second);
    CHECK_EQUAL(2, notes.requests);
    CHECK_EQUAL(fs::msg::DIR_REMOVE, notes.lastType);
    STRCMP_EQUAL("/ram/dir", notes.lastPath.c_str());
}

TEST(FsApi, RenameSendsBothPathsToTheFilesystemThatCoversThem)
{
    runScenario([] { results.status = fs::rename("/ram/a.txt", "/ram/dir/b.txt"); });

    CHECK_EQUAL(fs::SUCCESS, results.status);
    CHECK_EQUAL(1, notes.requests);
    CHECK_EQUAL(fs::msg::RENAME, notes.lastType);
    STRCMP_EQUAL("/ram/a.txt", notes.lastPath.c_str());
    STRCMP_EQUAL("/ram/dir/b.txt", notes.lastNewPath.c_str());
}

TEST(FsApi, RenameInTheRootFilesystemGoesToIt)
{
    runScenario([] { results.status = fs::rename("/a", "/b"); });

    CHECK_EQUAL(fs::SUCCESS, results.status);
    STRCMP_EQUAL("/a", notes.lastPath.c_str());
    STRCMP_EQUAL("/b", notes.lastNewPath.c_str());
}

TEST(FsApi, RenameBetweenTwoFilesystemsIsRefusedWithoutSending)
{
    runScenario([]
    {
        results.status = fs::rename("/ram/a", "/b");
        results.second = fs::rename("/b", "/ram/a");
    });

    CHECK_EQUAL(fs::CROSS_FILESYSTEM, results.status);
    CHECK_EQUAL(fs::CROSS_FILESYSTEM, results.second);
    CHECK_EQUAL(0, notes.requests);
}

TEST(FsApi, RenameReturnsTheStatusOfTheFilesystem)
{
    answer = fs::ENTRY_EXISTS;

    runScenario([] { results.status = fs::rename("/ram/a", "/ram/b"); });

    CHECK_EQUAL(fs::ENTRY_EXISTS, results.status);
}

TEST(FsApi, RenameReturnsNoEntryWhenNoFilesystemCoversAPath)
{
    runScenario([] { results.status = fs::rename("/ram/a", "relative"); });

    CHECK_EQUAL(fs::NO_ENTRY, results.status);
    CHECK_EQUAL(0, notes.requests);
}

TEST(FsApi, RenameRefusesPathsThatAreTooLong)
{
    runScenario([]
    {
        etl::string<MAX_PATH_LENGTH + 1> tooLong(MAX_PATH_LENGTH + 1, 'a');
        tooLong[0] = '/';
        results.status = fs::rename(etl::string_view(tooLong.c_str(), tooLong.size()), "/b");
        results.second = fs::rename("/b", etl::string_view(tooLong.c_str(), tooLong.size()));
    });

    CHECK_EQUAL(fs::INVALID_PARAMETER, results.status);
    CHECK_EQUAL(fs::INVALID_PARAMETER, results.second);
    CHECK_EQUAL(0, notes.requests);
}

TEST(FsApi, RenameCanBeCalledOnlyFromAPort)
{
    FakeTickSource tickSource;
    ipc::SystemBusStatic<1> bus;
    bus.makeActive();

    nps::FiberStatic<1024> fiber("plain", [](void*)
    {
        results.status = fs::rename("/a", "/b");
        nps::Scheduler::stop();
    }, nullptr, 1);

    nps::SchedulerStatic<1> scheduler(tickSource);
    scheduler.add(fiber);
    scheduler.run();

    CHECK_EQUAL(fs::SYSTEM_ERROR, results.status);
}
