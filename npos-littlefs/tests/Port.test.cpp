#include "mock/FakeICache.hpp"
#include "mock/RamFlash.hpp"

#include <cstring>

#include <libnpos/littlefs/Port.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::kernel;
using namespace npos::sys;

// The requests are given straight to handle(), no scheduler is needed.
namespace
{
    using FilesystemPort = littlefs::PortStatic<256, 2, 2, 2>;

    constexpr ipc::PortId PORT = 2;
    constexpr ipc::PortId CLIENT = 3;
    constexpr ipc::PortId OTHER_CLIENT = 4;
}

TEST_GROUP(LittlefsPort)
{
    mock::RamFlash flash;
    mock::FakeICache icache;
    FilesystemPort port{"fs", flash, &icache, "/ram", 4};

    void setup() override
    {
        port.setId(PORT);
    }

    template<typename Request>
    fs::Status send(Request& request, ipc::PortId sender = CLIENT)
    {
        request.sender = sender;
        port.handle(request);
        return request.getStatus();
    }

    fs::Status open(etl::string_view path, uint32_t flags, fs::File& file, ipc::PortId sender = CLIENT)
    {
        fs::msg::file::Open request(path, static_cast<fs::Flags>(flags));
        auto status = send(request, sender);
        file = request.getFile();
        return status;
    }

    fs::Status close(fs::File file, ipc::PortId sender = CLIENT)
    {
        fs::msg::file::Close request(file);
        return send(request, sender);
    }

    fs::Status write(fs::File file, const char* text, size_t& written, ipc::PortId sender = CLIENT)
    {
        fs::msg::file::Write request(file, etl::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text), std::strlen(text)));
        auto status = send(request, sender);
        written = request.getOutputLength();
        return status;
    }

    fs::Status read(fs::File file, etl::span<uint8_t> buffer, size_t maxLength, size_t& bytesRead, ipc::PortId sender = CLIENT)
    {
        fs::msg::file::Read request(file, buffer, maxLength);
        auto status = send(request, sender);
        bytesRead = request.getOutputLength();
        return status;
    }

    // Creates the file with the text and closes it.
    void create(const char* path, const char* text)
    {
        fs::File file;
        size_t written = 0;

        CHECK_EQUAL(fs::SUCCESS, open(path, fs::WRITE_ONLY | fs::CREATE | fs::TRUNCATE, file));
        CHECK_EQUAL(fs::SUCCESS, write(file, text, written));
        CHECK_EQUAL(fs::SUCCESS, close(file));
    }

    fs::Status openDir(etl::string_view path, fs::Dir& dir, ipc::PortId sender = CLIENT)
    {
        fs::msg::dir::Open request(path);
        auto status = send(request, sender);
        dir = request.getDir();
        return status;
    }

    fs::Status readDir(fs::Dir dir, fs::Info& info, ipc::PortId sender = CLIENT)
    {
        fs::msg::dir::Read request(dir, info);
        return send(request, sender);
    }

    fs::Status closeDir(fs::Dir dir, ipc::PortId sender = CLIENT)
    {
        fs::msg::dir::Close request(dir);
        return send(request, sender);
    }

    fs::Status makeDir(etl::string_view path)
    {
        fs::msg::dir::Make request(path);
        return send(request);
    }

    fs::Status removeFile(etl::string_view path)
    {
        fs::msg::file::Remove request(path);
        return send(request);
    }

    fs::Status removeDir(etl::string_view path)
    {
        fs::msg::dir::Remove request(path);
        return send(request);
    }

    fs::Status rename(etl::string_view oldPath, etl::string_view newPath)
    {
        etl::string<2 * sys::MAX_PATH_LENGTH> paths;
        paths.append(oldPath.data(), oldPath.size());
        paths.append(newPath.data(), newPath.size());

        fs::msg::Rename request(etl::string_view(paths.c_str(), paths.size()), oldPath.size());
        return send(request);
    }

    // The text of a file, to see where a rename moved it.
    etl::string<32> contentOf(const char* path)
    {
        fs::File file;
        uint8_t buffer[32] = {};
        size_t bytesRead = 0;

        if(open(path, fs::READ_ONLY, file) != fs::SUCCESS)
            return etl::string<32>("<missing>");

        read(file, buffer, sizeof(buffer), bytesRead);
        close(file);
        return etl::string<32>(reinterpret_cast<const char*>(buffer), bytesRead);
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
    fs::File file;

    CHECK_EQUAL(fs::IO_ERROR, open("/ram/a.txt", fs::READ_WRITE | fs::CREATE, file));
    CHECK_EQUAL(fs::IO_ERROR, makeDir("/ram/dir"));
}

TEST(LittlefsPort, DoesNotSupportOtherRequests)
{
    port.mount();

    ipc::Message message{};
    message.type = 0x7FFF;
    port.handle(message);

    CHECK_EQUAL(ipc::Message::MESSAGE_NOT_SUPPORTED, message.output.status);
}

TEST(LittlefsPort, OpensAFileOfThisPortAndTakesTheMountPathOff)
{
    port.mount();
    fs::File file;

    // Without taking "/ram" off, littlefs would look for the file in a directory that does not exist.
    CHECK_EQUAL(fs::SUCCESS, open("/ram/a.txt", fs::READ_WRITE | fs::CREATE, file));

    CHECK((fs::File{PORT, 0} == file));
}

TEST(LittlefsPort, RootFilesystemTakesNothingOff)
{
    FilesystemPort root{"root", flash, nullptr, "/", 1};
    root.setId(PORT);
    root.mount();

    fs::msg::file::Open request("/a.txt", static_cast<fs::Flags>(fs::READ_WRITE | fs::CREATE));
    root.handle(request);

    CHECK_EQUAL(fs::SUCCESS, request.getStatus());
}

TEST(LittlefsPort, GivesTheNextSlotToTheNextFileAndRunsOutOfThem)
{
    port.mount();
    fs::File first, second, third;

    CHECK_EQUAL(fs::SUCCESS, open("/ram/a.txt", fs::READ_WRITE | fs::CREATE, first));
    CHECK_EQUAL(0, first.object);
    CHECK_EQUAL(fs::SUCCESS, open("/ram/b.txt", fs::READ_WRITE | fs::CREATE, second));
    CHECK_EQUAL(1, second.object);

    CHECK_EQUAL(fs::NO_MEMORY, open("/ram/c.txt", fs::READ_WRITE | fs::CREATE, third));
}

TEST(LittlefsPort, ClosingAFileFreesItsSlot)
{
    port.mount();
    fs::File first, second, third;

    open("/ram/a.txt", fs::READ_WRITE | fs::CREATE, first);
    open("/ram/b.txt", fs::READ_WRITE | fs::CREATE, second);

    CHECK_EQUAL(fs::SUCCESS, close(first));

    CHECK_EQUAL(fs::SUCCESS, open("/ram/c.txt", fs::READ_WRITE | fs::CREATE, third));
    CHECK_EQUAL(0, third.object);
}

TEST(LittlefsPort, FailsToOpenAMissingFileWithoutCreate)
{
    port.mount();
    fs::File file;

    CHECK_EQUAL(fs::NO_ENTRY, open("/ram/missing.txt", fs::READ_ONLY, file));
}

TEST(LittlefsPort, FailsToCreateAnExistingFileWithExclusive)
{
    port.mount();
    create("/ram/a.txt", "x");
    fs::File file;

    CHECK_EQUAL(fs::ENTRY_EXISTS, open("/ram/a.txt", fs::READ_WRITE | fs::CREATE | fs::EXCLUSIVE, file));
}

TEST(LittlefsPort, RefusesPathsOutsideTheMountPath)
{
    port.mount();
    fs::File file;

    CHECK_EQUAL(fs::NO_ENTRY, open("/etc/a.txt", fs::READ_WRITE | fs::CREATE, file));
    // "/ramdisk" only starts like "/ram", it is not under it.
    CHECK_EQUAL(fs::NO_ENTRY, open("/ramdisk/a.txt", fs::READ_WRITE | fs::CREATE, file));
    CHECK_EQUAL(fs::NO_ENTRY, open("/ra", fs::READ_WRITE | fs::CREATE, file));
}

TEST(LittlefsPort, OpeningTheMountPathItselfIsADirectory)
{
    port.mount();
    fs::File file;

    CHECK_EQUAL(fs::IS_A_DIRECTORY, open("/ram", fs::READ_ONLY, file));
}

TEST(LittlefsPort, RefusesTooLongPaths)
{
    port.mount();
    fs::File file;

    etl::string<MAX_PATH_LENGTH + 8> path("/ram/");
    path.append(MAX_PATH_LENGTH + 1, 'a');

    CHECK_EQUAL(fs::INVALID_PARAMETER, open(path, fs::READ_ONLY, file));
}

TEST(LittlefsPort, ReadsWhatWasWritten)
{
    port.mount();
    create("/ram/a.txt", "hello");

    fs::File file;
    uint8_t buffer[16] = {};
    size_t bytesRead = 99;

    CHECK_EQUAL(fs::SUCCESS, open("/ram/a.txt", fs::READ_ONLY, file));
    CHECK_EQUAL(fs::SUCCESS, read(file, buffer, sizeof(buffer), bytesRead));

    CHECK_EQUAL(5, bytesRead);
    MEMCMP_EQUAL("hello", buffer, 5);
}

TEST(LittlefsPort, ReadsPieceByPieceAndThenReportsTheEnd)
{
    port.mount();
    create("/ram/a.txt", "abcdef");

    fs::File file;
    uint8_t buffer[16] = {};
    size_t bytesRead = 0;

    open("/ram/a.txt", fs::READ_ONLY, file);

    CHECK_EQUAL(fs::SUCCESS, read(file, buffer, 4, bytesRead));
    CHECK_EQUAL(4, bytesRead);
    MEMCMP_EQUAL("abcd", buffer, 4);

    CHECK_EQUAL(fs::SUCCESS, read(file, buffer, 4, bytesRead));
    CHECK_EQUAL(2, bytesRead);
    MEMCMP_EQUAL("ef", buffer, 2);

    CHECK_EQUAL(fs::SUCCESS, read(file, buffer, 4, bytesRead));
    CHECK_EQUAL(0, bytesRead);
}

TEST(LittlefsPort, NeverReadsMoreThanTheBufferHolds)
{
    port.mount();
    create("/ram/a.txt", "0123456789");

    fs::File file;
    uint8_t buffer[4 + 4];
    std::memset(buffer, '#', sizeof(buffer));
    size_t bytesRead = 0;

    open("/ram/a.txt", fs::READ_ONLY, file);

    // The caller asks for more than its buffer, only the first 4 bytes are the buffer.
    CHECK_EQUAL(fs::SUCCESS, read(file, etl::span<uint8_t>(buffer, 4), 8, bytesRead));

    CHECK_EQUAL(4, bytesRead);
    MEMCMP_EQUAL("0123####", buffer, 8);
}

TEST(LittlefsPort, KeepsTheDataAfterRemounting)
{
    port.mount();
    create("/ram/a.txt", "persistent");

    FilesystemPort second{"fs2", flash, nullptr, "/ram", 1};
    second.setId(PORT);
    second.mount();

    fs::msg::file::Open open("/ram/a.txt", fs::READ_ONLY);
    open.sender = CLIENT;
    second.handle(open);
    CHECK_EQUAL(fs::SUCCESS, open.getStatus());

    uint8_t buffer[16] = {};
    auto file = open.getFile();
    fs::msg::file::Read read(file, buffer, sizeof(buffer));
    read.sender = CLIENT;
    second.handle(read);

    CHECK_EQUAL(10, read.getOutputLength());
    MEMCMP_EQUAL("persistent", buffer, 10);
}

TEST(LittlefsPort, AppendsAndTruncates)
{
    port.mount();
    create("/ram/a.txt", "abc");

    fs::File file;
    size_t written = 0;
    uint8_t buffer[16] = {};
    size_t bytesRead = 0;

    open("/ram/a.txt", fs::WRITE_ONLY | fs::APPEND, file);
    write(file, "def", written);
    close(file);

    open("/ram/a.txt", fs::READ_ONLY, file);
    read(file, buffer, sizeof(buffer), bytesRead);
    close(file);
    CHECK_EQUAL(6, bytesRead);
    MEMCMP_EQUAL("abcdef", buffer, 6);

    create("/ram/a.txt", "z");

    open("/ram/a.txt", fs::READ_ONLY, file);
    read(file, buffer, sizeof(buffer), bytesRead);
    CHECK_EQUAL(1, bytesRead);
}

TEST(LittlefsPort, ReportsTheNumberOfWrittenBytes)
{
    port.mount();
    fs::File file;
    size_t written = 0;

    open("/ram/a.txt", fs::WRITE_ONLY | fs::CREATE, file);

    CHECK_EQUAL(fs::SUCCESS, write(file, "hello", written));
    CHECK_EQUAL(5, written);
}

TEST(LittlefsPort, RefusesWritingToAFileOpenedForReading)
{
    port.mount();
    create("/ram/a.txt", "abc");
    fs::File file;
    size_t written = 99;

    open("/ram/a.txt", fs::READ_ONLY, file);

    CHECK(fs::SUCCESS != write(file, "x", written));
    CHECK_EQUAL(0, written);
}

TEST(LittlefsPort, RefusesReadingAFileOpenedForWriting)
{
    port.mount();
    fs::File file;
    uint8_t buffer[4];
    size_t bytesRead = 99;

    open("/ram/a.txt", fs::WRITE_ONLY | fs::CREATE, file);

    CHECK_EQUAL(fs::INVALID_PARAMETER, read(file, buffer, sizeof(buffer), bytesRead));
    CHECK_EQUAL(0, bytesRead);
}

TEST(LittlefsPort, OnlyTheOwnerUsesAnOpenFile)
{
    port.mount();
    fs::File file;
    size_t written = 0;
    uint8_t buffer[4];
    size_t bytesRead = 0;

    open("/ram/a.txt", fs::READ_WRITE | fs::CREATE, file);

    CHECK_EQUAL(fs::LOCKED, write(file, "x", written, OTHER_CLIENT));
    CHECK_EQUAL(fs::LOCKED, read(file, buffer, sizeof(buffer), bytesRead, OTHER_CLIENT));
    CHECK_EQUAL(fs::LOCKED, close(file, OTHER_CLIENT));

    CHECK_EQUAL(fs::SUCCESS, close(file));
}

TEST(LittlefsPort, RefusesFilesThatAreNotOpenOrNotOfThisPort)
{
    port.mount();
    fs::File file;

    CHECK_EQUAL(fs::INVALID_PARAMETER, close(fs::File{PORT, 0}));
    CHECK_EQUAL(fs::INVALID_PARAMETER, close(fs::File{PORT, 9}));
    CHECK_EQUAL(fs::INVALID_PARAMETER, close(fs::File{PORT + 1, 0}));

    open("/ram/a.txt", fs::READ_WRITE | fs::CREATE, file);
    close(file);

    CHECK_EQUAL(fs::INVALID_PARAMETER, close(file));
}

TEST(LittlefsPort, RemovesAFile)
{
    port.mount();
    create("/ram/a.txt", "abc");
    fs::File file;

    CHECK_EQUAL(fs::SUCCESS, removeFile("/ram/a.txt"));

    CHECK_EQUAL(fs::NO_ENTRY, open("/ram/a.txt", fs::READ_ONLY, file));
    CHECK_EQUAL(fs::NO_ENTRY, removeFile("/ram/a.txt"));
}

TEST(LittlefsPort, RefusesRemovingADirectoryAsAFileAndTheOtherWayRound)
{
    port.mount();
    create("/ram/a.txt", "abc");
    makeDir("/ram/dir");

    CHECK_EQUAL(fs::IS_A_DIRECTORY, removeFile("/ram/dir"));
    CHECK_EQUAL(fs::NOT_A_DIRECTORY, removeDir("/ram/a.txt"));

    fs::File file;
    CHECK_EQUAL(fs::SUCCESS, open("/ram/a.txt", fs::READ_ONLY, file));
}

TEST(LittlefsPort, RemoveTakesTheMountPathOffAndRefusesOtherPaths)
{
    port.mount();

    CHECK_EQUAL(fs::NO_ENTRY, removeFile("/etc/a.txt"));
    CHECK_EQUAL(fs::NO_ENTRY, removeDir("/ramdisk/dir"));
}

TEST(LittlefsPort, MakesAndRemovesDirectories)
{
    port.mount();
    fs::Dir dir;

    CHECK_EQUAL(fs::SUCCESS, makeDir("/ram/dir"));
    CHECK_EQUAL(fs::ENTRY_EXISTS, makeDir("/ram/dir"));
    CHECK_EQUAL(fs::SUCCESS, openDir("/ram/dir", dir));
    closeDir(dir);

    CHECK_EQUAL(fs::SUCCESS, removeDir("/ram/dir"));

    CHECK_EQUAL(fs::NO_ENTRY, openDir("/ram/dir", dir));
}

TEST(LittlefsPort, DoesNotRemoveANotEmptyDirectory)
{
    port.mount();
    makeDir("/ram/dir");
    create("/ram/dir/a.txt", "abc");

    CHECK_EQUAL(fs::NOT_EMPTY, removeDir("/ram/dir"));
}

TEST(LittlefsPort, OpeningAFileAsADirectoryFails)
{
    port.mount();
    create("/ram/a.txt", "abc");
    fs::Dir dir;

    CHECK_EQUAL(fs::NOT_A_DIRECTORY, openDir("/ram/a.txt", dir));
}

TEST(LittlefsPort, ReadsTheEntriesOfADirectoryWithoutDotsAndThenReportsTheEnd)
{
    port.mount();
    makeDir("/ram/sub");
    create("/ram/a.txt", "abc");

    fs::Dir dir;
    fs::Info info;
    bool foundFile = false;
    bool foundDirectory = false;
    size_t count = 0;

    CHECK_EQUAL(fs::SUCCESS, openDir("/ram", dir));

    while(readDir(dir, info) == fs::SUCCESS)
    {
        ++count;

        if(info.path == "a.txt")
        {
            foundFile = true;
            CHECK_EQUAL(fs::Info::FILE, info.type);
            CHECK_EQUAL(3, info.size);
        }

        if(info.path == "sub")
        {
            foundDirectory = true;
            CHECK_EQUAL(fs::Info::DIRECTORY, info.type);
        }
    }

    CHECK_EQUAL(2, count);
    CHECK(foundFile);
    CHECK(foundDirectory);
    CHECK_EQUAL(fs::END_OF_DIRECTORY, readDir(dir, info));
}

TEST(LittlefsPort, OnlyTheOwnerUsesAnOpenDirectory)
{
    port.mount();
    fs::Dir dir;
    fs::Info info;

    openDir("/ram", dir);

    CHECK_EQUAL(fs::LOCKED, readDir(dir, info, OTHER_CLIENT));
    CHECK_EQUAL(fs::LOCKED, closeDir(dir, OTHER_CLIENT));
    CHECK_EQUAL(fs::SUCCESS, closeDir(dir));
}

TEST(LittlefsPort, ClosingADirectoryFreesItsSlotAndTheNumberOfThemIsLimited)
{
    port.mount();
    fs::Dir first, second, third;

    CHECK_EQUAL(fs::SUCCESS, openDir("/ram", first));
    CHECK_EQUAL(fs::SUCCESS, openDir("/ram", second));
    CHECK_EQUAL(fs::NO_MEMORY, openDir("/ram", third));

    closeDir(first);

    CHECK_EQUAL(fs::SUCCESS, openDir("/ram", third));
    CHECK_EQUAL(0, third.object);

    CHECK_EQUAL(fs::SUCCESS, closeDir(third));
    CHECK_EQUAL(fs::INVALID_PARAMETER, closeDir(third));
}

TEST(LittlefsPort, FilesAndDirectoriesHaveSeparateSlots)
{
    port.mount();
    fs::File file;
    fs::Dir dir;

    CHECK_EQUAL(fs::SUCCESS, open("/ram/a.txt", fs::READ_WRITE | fs::CREATE, file));
    CHECK_EQUAL(fs::SUCCESS, open("/ram/b.txt", fs::READ_WRITE | fs::CREATE, file));
    CHECK_EQUAL(fs::SUCCESS, openDir("/ram", dir));
}

TEST(LittlefsPort, RenamesAFileAndKeepsItsContent)
{
    port.mount();
    create("/ram/a.txt", "content");

    CHECK_EQUAL(fs::SUCCESS, rename("/ram/a.txt", "/ram/b.txt"));

    STRCMP_EQUAL("content", contentOf("/ram/b.txt").c_str());
    STRCMP_EQUAL("<missing>", contentOf("/ram/a.txt").c_str());
}

TEST(LittlefsPort, RenamesAFileIntoAnotherDirectory)
{
    port.mount();
    makeDir("/ram/dir");
    create("/ram/a.txt", "x");

    CHECK_EQUAL(fs::SUCCESS, rename("/ram/a.txt", "/ram/dir/a.txt"));

    STRCMP_EQUAL("x", contentOf("/ram/dir/a.txt").c_str());
}

TEST(LittlefsPort, RenamesADirectoryWithWhatIsInIt)
{
    port.mount();
    makeDir("/ram/dir");
    create("/ram/dir/a.txt", "inside");

    CHECK_EQUAL(fs::SUCCESS, rename("/ram/dir", "/ram/moved"));

    STRCMP_EQUAL("inside", contentOf("/ram/moved/a.txt").c_str());
    fs::Dir dir;
    CHECK_EQUAL(fs::NO_ENTRY, openDir("/ram/dir", dir));
}

TEST(LittlefsPort, RenameDoesNotReplaceAnExistingEntry)
{
    port.mount();
    create("/ram/a.txt", "one");
    create("/ram/b.txt", "two");
    makeDir("/ram/dir");

    CHECK_EQUAL(fs::ENTRY_EXISTS, rename("/ram/a.txt", "/ram/b.txt"));
    CHECK_EQUAL(fs::ENTRY_EXISTS, rename("/ram/a.txt", "/ram/dir"));

    STRCMP_EQUAL("one", contentOf("/ram/a.txt").c_str());
    STRCMP_EQUAL("two", contentOf("/ram/b.txt").c_str());
}

TEST(LittlefsPort, RenameOfAPathToItselfIsAnErrorAndLeavesTheFile)
{
    port.mount();
    create("/ram/a.txt", "one");

    CHECK_EQUAL(fs::ENTRY_EXISTS, rename("/ram/a.txt", "/ram/a.txt"));

    STRCMP_EQUAL("one", contentOf("/ram/a.txt").c_str());
}

TEST(LittlefsPort, RenameOfAMissingEntryIsNoEntry)
{
    port.mount();

    CHECK_EQUAL(fs::NO_ENTRY, rename("/ram/missing", "/ram/b"));
}

TEST(LittlefsPort, RenameIntoADirectoryThatDoesNotExistIsNoEntry)
{
    port.mount();
    create("/ram/a.txt", "x");

    CHECK_EQUAL(fs::NO_ENTRY, rename("/ram/a.txt", "/ram/nope/a.txt"));
    STRCMP_EQUAL("x", contentOf("/ram/a.txt").c_str());
}

TEST(LittlefsPort, RenameCannotMoveADirectoryIntoItself)
{
    port.mount();
    makeDir("/ram/dir");

    CHECK_EQUAL(fs::INVALID_PARAMETER, rename("/ram/dir", "/ram/dir/sub"));
    // "/ram/dir2" only starts like "/ram/dir", it is not inside of it.
    CHECK_EQUAL(fs::SUCCESS, rename("/ram/dir", "/ram/dir2"));
}

TEST(LittlefsPort, RenameRefusesTheRoot)
{
    FilesystemPort root{"root", flash, nullptr, "/", 1};
    root.setId(PORT);
    root.mount();

    fs::msg::Rename request("//x", 1);
    request.sender = CLIENT;
    root.handle(request);

    CHECK_EQUAL(fs::INVALID_PARAMETER, request.getStatus());
}

TEST(LittlefsPort, RenameRefusesPathsOutsideTheMountPath)
{
    port.mount();
    create("/ram/a.txt", "x");

    CHECK_EQUAL(fs::NO_ENTRY, rename("/ram/a.txt", "/etc/a.txt"));
    CHECK_EQUAL(fs::NO_ENTRY, rename("/etc/a.txt", "/ram/a.txt"));
    CHECK_EQUAL(fs::NO_ENTRY, rename("/ram/a.txt", "/ramdisk/a.txt"));
}

TEST(LittlefsPort, RenameBeforeMountingIsAnIoError)
{
    CHECK_EQUAL(fs::IO_ERROR, rename("/ram/a", "/ram/b"));
}
