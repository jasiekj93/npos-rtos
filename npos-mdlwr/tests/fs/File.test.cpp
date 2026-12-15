#include "mock/Rig.hpp"

#include <libnpos/mdlwr/Api.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos;

// copy, move, read and write of files. The cases that were wrong before are here: a target that exists was replaced and
// its old end stayed, a file moved onto itself was removed, the status of the read and the close was lost, and write
// wrote as many bytes as the old size of the file.
TEST_GROUP(File)
{
    static constexpr size_t BIG = 1100;     // longer than the chunks of read() and write() (1024)

    mock::Rig rig;
    mdlwr::Status result[3] = {mdlwr::SYSTEM_ERROR, mdlwr::SYSTEM_ERROR, mdlwr::SYSTEM_ERROR};

    static etl::span<const uint8_t> bytes(const char* text)
    {
        return etl::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text), std::strlen(text));
    }

    // The file has the bytes of byteAt(), all of them.
    static bool isPattern(etl::string_view path, size_t size)
    {
        static uint8_t buffer[BIG + 8];

        if(mock::Rig::readInto(path, etl::span<uint8_t>(buffer, sizeof(buffer))) != static_cast<long>(size))
            return false;

        for(size_t i = 0; i < size; i++)
        {
            if(buffer[i] != mock::Rig::byteAt(i))
                return false;
        }

        return true;
    }
};

// ----- copy

TEST(File, CopiesAFileAndLeavesTheOriginal)
{
    etl::string<64> copy, original;

    rig.run([&]
    {
        mock::Rig::make("/a", "hello");
        result[0] = mdlwr::fs::file::copy("/a", "/b");
        copy = mock::Rig::read("/b");
        original = mock::Rig::read("/a");
    });

    CHECK(rig.finished);
    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    STRCMP_EQUAL("hello", copy.c_str());
    STRCMP_EQUAL("hello", original.c_str());
}

TEST(File, CopiesAnEmptyFile)
{
    long size = -2;

    rig.run([&]
    {
        mock::Rig::make("/a", "");
        result[0] = mdlwr::fs::file::copy("/a", "/b");
        size = mock::Rig::sizeOf("/b");
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(0, size);
}

TEST(File, CopiesFilesAroundTheSizeOfItsBuffer)
{
    bool same[4] = {false, false, false, false};

    rig.run([&]
    {
        mock::Rig::makePattern("/255", 255);
        mock::Rig::makePattern("/256", 256);
        mock::Rig::makePattern("/257", 257);
        mock::Rig::makePattern("/big", BIG);
        result[0] = mdlwr::fs::file::copy("/255", "/c255");
        result[1] = mdlwr::fs::file::copy("/256", "/c256");
        result[2] = mdlwr::fs::file::copy("/257", "/c257");
        same[0] = isPattern("/c255", 255);
        same[1] = isPattern("/c256", 256);
        same[2] = isPattern("/c257", 257);

        // The fourth does not have a result of its own, it is the last of the run.
        mdlwr::fs::file::copy("/big", "/cbig");
        same[3] = isPattern("/cbig", BIG);
    });

    CHECK(rig.finished);

    for(int i = 0; i < 3; i++)
        CHECK_EQUAL(mdlwr::SUCCESS, result[i]);

    for(int i = 0; i < 4; i++)
        CHECK(same[i]);
}

TEST(File, CopiesToAnotherFilesystem)
{
    etl::string<64> copy;

    rig.run([&]
    {
        mock::Rig::make("/a", "far");
        result[0] = mdlwr::fs::file::copy("/a", "/ram/a");
        copy = mock::Rig::read("/ram/a");
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    STRCMP_EQUAL("far", copy.c_str());
}

TEST(File, CopyDoesNotReplaceAFileThatExistsAndLeavesBothAsTheyWere)
{
    etl::string<64> source, target;

    rig.run([&]
    {
        mock::Rig::make("/a", "abc");
        mock::Rig::make("/b", "123456");
        result[0] = mdlwr::fs::file::copy("/a", "/b");
        source = mock::Rig::read("/a");
        target = mock::Rig::read("/b");
    });

    CHECK_EQUAL(mdlwr::ENTRY_EXISTS, result[0]);
    STRCMP_EQUAL("abc", source.c_str());
    STRCMP_EQUAL("123456", target.c_str());
}

TEST(File, CopyOfAFileToItselfIsRefusedAndLeavesIt)
{
    etl::string<64> content;

    rig.run([&]
    {
        mock::Rig::make("/a", "keep");
        result[0] = mdlwr::fs::file::copy("/a", "/a");
        content = mock::Rig::read("/a");
    });

    CHECK_EQUAL(mdlwr::ENTRY_EXISTS, result[0]);
    STRCMP_EQUAL("keep", content.c_str());
}

TEST(File, CopyReportsAMissingSourceAndMakesNothing)
{
    bool made = true;

    rig.run([&]
    {
        result[0] = mdlwr::fs::file::copy("/missing", "/b");
        made = (mock::Rig::sizeOf("/b") >= 0);
    });

    CHECK_EQUAL(mdlwr::NO_ENTRY, result[0]);
    CHECK(not made);
}

TEST(File, CopyOfADirectoryMakesNothing)
{
    bool made = true;

    rig.run([&]
    {
        sys::fs::dir::make("/d");
        result[0] = mdlwr::fs::file::copy("/d", "/b");
        made = (mock::Rig::sizeOf("/b") >= 0);
    });

    CHECK_EQUAL(mdlwr::IS_A_DIRECTORY, result[0]);
    CHECK(not made);
}

TEST(File, CopyIntoADirectoryThatDoesNotExistKeepsTheSource)
{
    etl::string<64> source;

    rig.run([&]
    {
        mock::Rig::make("/a", "keep");
        result[0] = mdlwr::fs::file::copy("/a", "/nope/b");
        source = mock::Rig::read("/a");
    });

    CHECK_EQUAL(mdlwr::NO_ENTRY, result[0]);
    STRCMP_EQUAL("keep", source.c_str());
}

TEST(File, CopyOntoADirectoryFailsAndLeavesIt)
{
    bool intact = false;

    rig.run([&]
    {
        mock::Rig::make("/a", "x");
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/inside", "keep");
        result[0] = mdlwr::fs::file::copy("/a", "/d");
        intact = (mock::Rig::read("/d/inside") == "keep");
    });

    CHECK(result[0] != mdlwr::SUCCESS);
    CHECK(intact);
}

TEST(File, CopyReportsAWriteThatFailedWhenTheNewFileIsClosed)
{
    // The data is in the cache of the filesystem until the file is closed, so only the status of the close tells.
    rig.run([&]
    {
        mock::Rig::make("/a", "data");
        rig.rootFlash.failProgram = true;
        result[0] = mdlwr::fs::file::copy("/a", "/b");
        rig.rootFlash.failProgram = false;
    });

    CHECK(rig.finished);
    CHECK_EQUAL(mdlwr::IO_ERROR, result[0]);
}

// ----- move

TEST(File, MovesAFileAndTheOldOneIsGone)
{
    etl::string<64> moved;
    long oldSize = 0;

    rig.run([&]
    {
        mock::Rig::make("/a", "hello");
        result[0] = mdlwr::fs::file::move("/a", "/b");
        moved = mock::Rig::read("/b");
        oldSize = mock::Rig::sizeOf("/a");
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    STRCMP_EQUAL("hello", moved.c_str());
    CHECK_EQUAL(-1, oldSize);
}

TEST(File, MovesAFileToAnotherFilesystemByCopyingAndRemoving)
{
    bool same = false;
    long oldSize = 0;

    rig.run([&]
    {
        mock::Rig::makePattern("/a", BIG);
        result[0] = mdlwr::fs::file::move("/a", "/ram/a");
        same = isPattern("/ram/a", BIG);
        oldSize = mock::Rig::sizeOf("/a");
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK(same);
    CHECK_EQUAL(-1, oldSize);
}

TEST(File, MoveOfAFileOntoItselfIsRefusedAndKeepsIt)
{
    etl::string<64> content;

    rig.run([&]
    {
        mock::Rig::make("/a", "keep");
        result[0] = mdlwr::fs::file::move("/a", "/a");
        content = mock::Rig::read("/a");
    });

    CHECK_EQUAL(mdlwr::ENTRY_EXISTS, result[0]);
    STRCMP_EQUAL("keep", content.c_str());
}

TEST(File, MoveDoesNotReplaceAFileThatExistsInTheSameOrAnotherFilesystem)
{
    etl::string<64> source, same, other;

    rig.run([&]
    {
        mock::Rig::make("/a", "abc");
        mock::Rig::make("/b", "123456");
        mock::Rig::make("/ram/b", "654321");
        result[0] = mdlwr::fs::file::move("/a", "/b");
        result[1] = mdlwr::fs::file::move("/a", "/ram/b");
        source = mock::Rig::read("/a");
        same = mock::Rig::read("/b");
        other = mock::Rig::read("/ram/b");
    });

    CHECK_EQUAL(mdlwr::ENTRY_EXISTS, result[0]);
    CHECK_EQUAL(mdlwr::ENTRY_EXISTS, result[1]);
    STRCMP_EQUAL("abc", source.c_str());
    STRCMP_EQUAL("123456", same.c_str());
    STRCMP_EQUAL("654321", other.c_str());
}

TEST(File, MoveReportsAMissingSource)
{
    rig.run([&]
    {
        result[0] = mdlwr::fs::file::move("/missing", "/b");
        result[1] = mdlwr::fs::file::move("/missing", "/ram/b");
    });

    CHECK_EQUAL(mdlwr::NO_ENTRY, result[0]);
    CHECK_EQUAL(mdlwr::NO_ENTRY, result[1]);
}

TEST(File, MoveToAnotherFilesystemKeepsTheSourceWhenTheCopyFails)
{
    etl::string<64> source;

    rig.run([&]
    {
        mock::Rig::make("/a", "data");
        rig.ramFlash.failProgram = true;
        result[0] = mdlwr::fs::file::move("/a", "/ram/a");
        rig.ramFlash.failProgram = false;
        source = mock::Rig::read("/a");
    });

    CHECK(rig.finished);
    CHECK_EQUAL(mdlwr::IO_ERROR, result[0]);
    STRCMP_EQUAL("data", source.c_str());
}

// ----- read

TEST(File, ReadsAWholeFileAndTellsItsSize)
{
    uint8_t buffer[16];
    size_t bytesRead = 99;

    rig.run([&]
    {
        mock::Rig::make("/a", "hello");
        result[0] = mdlwr::fs::file::read("/a", buffer, bytesRead);
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(5, bytesRead);
    MEMCMP_EQUAL("hello", buffer, 5);
}

TEST(File, ReadsAFileThatFillsTheBufferExactly)
{
    uint8_t buffer[5];
    size_t bytesRead = 99;

    rig.run([&]
    {
        mock::Rig::make("/a", "hello");
        result[0] = mdlwr::fs::file::read("/a", buffer, bytesRead);
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(5, bytesRead);
    MEMCMP_EQUAL("hello", buffer, 5);
}

TEST(File, ReadsAnEmptyFile)
{
    uint8_t buffer[4];
    size_t bytesRead = 99;

    rig.run([&]
    {
        mock::Rig::make("/a", "");
        result[0] = mdlwr::fs::file::read("/a", buffer, bytesRead);
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(0, bytesRead);
}

TEST(File, ReadsAFileLongerThanItsChunk)
{
    static uint8_t buffer[BIG + 8];
    size_t bytesRead = 99;

    rig.run([&]
    {
        mock::Rig::makePattern("/a", BIG);
        result[0] = mdlwr::fs::file::read("/a", buffer, bytesRead);
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(BIG, bytesRead);

    for(size_t i = 0; i < BIG; i++)
        CHECK_EQUAL(mock::Rig::byteAt(i), buffer[i]);
}

TEST(File, ReadOfAFileThatDoesNotFitReadsNothingAndTouchesNothing)
{
    uint8_t buffer[8];
    std::memset(buffer, '#', sizeof(buffer));
    size_t bytesRead = 99;

    rig.run([&]
    {
        mock::Rig::make("/a", "0123456789");
        result[0] = mdlwr::fs::file::read("/a", etl::span<uint8_t>(buffer, 4), bytesRead);
    });

    CHECK_EQUAL(mdlwr::INVALID_PARAMETER, result[0]);
    CHECK_EQUAL(0, bytesRead);
    MEMCMP_EQUAL("########", buffer, 8);
}

TEST(File, ReadReportsAMissingFileAndADirectoryWithZeroBytes)
{
    uint8_t buffer[8];
    size_t first = 99;
    size_t second = 99;

    rig.run([&]
    {
        sys::fs::dir::make("/d");
        result[0] = mdlwr::fs::file::read("/missing", buffer, first);
        result[1] = mdlwr::fs::file::read("/d", buffer, second);
    });

    CHECK_EQUAL(mdlwr::NO_ENTRY, result[0]);
    CHECK_EQUAL(mdlwr::IS_A_DIRECTORY, result[1]);
    CHECK_EQUAL(0, first);
    CHECK_EQUAL(0, second);
}

TEST(File, ReadClosesTheFileSoItCanBeReadAgainAndAgain)
{
    uint8_t buffer[8];
    size_t bytesRead = 0;

    rig.run([&]
    {
        mock::Rig::make("/a", "abc");

        // The filesystem has two slots of files.
        for(int i = 0; i < 5; i++)
            result[i % 3] = mdlwr::fs::file::read("/a", buffer, bytesRead);
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(mdlwr::SUCCESS, result[1]);
    CHECK_EQUAL(mdlwr::SUCCESS, result[2]);
    CHECK_EQUAL(3, bytesRead);
}

// ----- write

TEST(File, WriteReplacesTheWholeContent)
{
    etl::string<64> content;

    rig.run([&]
    {
        mock::Rig::make("/a", "oldoldold");
        result[0] = mdlwr::fs::file::write("/a", bytes("new"), false);
        content = mock::Rig::read("/a");
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    STRCMP_EQUAL("new", content.c_str());
}

TEST(File, WriteAppendsToTheEndAlsoWhenTheOldContentIsLonger)
{
    etl::string<64> content;

    rig.run([&]
    {
        mock::Rig::make("/a", "abcdefgh");
        result[0] = mdlwr::fs::file::write("/a", bytes("xy"), true);
        result[1] = mdlwr::fs::file::write("/a", bytes("z"), true);
        content = mock::Rig::read("/a");
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(mdlwr::SUCCESS, result[1]);
    STRCMP_EQUAL("abcdefghxyz", content.c_str());
}

TEST(File, WriteOfNothingEmptiesTheFileOrLeavesItWhenAppending)
{
    long emptied = -2;
    etl::string<64> kept;

    rig.run([&]
    {
        mock::Rig::make("/a", "old");
        mock::Rig::make("/b", "keep");
        result[0] = mdlwr::fs::file::write("/a", etl::span<const uint8_t>(), false);
        result[1] = mdlwr::fs::file::write("/b", etl::span<const uint8_t>(), true);
        emptied = mock::Rig::sizeOf("/a");
        kept = mock::Rig::read("/b");
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(mdlwr::SUCCESS, result[1]);
    CHECK_EQUAL(0, emptied);
    STRCMP_EQUAL("keep", kept.c_str());
}

TEST(File, WriteWritesAnInputLongerThanItsChunk)
{
    static uint8_t input[BIG];
    bool same = false;

    for(size_t i = 0; i < BIG; i++)
        input[i] = mock::Rig::byteAt(i);

    rig.run([&]
    {
        mock::Rig::make("/a", "old");
        result[0] = mdlwr::fs::file::write("/a", input, false);
        same = isPattern("/a", BIG);
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK(same);
}

TEST(File, WriteDoesNotCreateAFile)
{
    long size = 0;

    rig.run([&]
    {
        result[0] = mdlwr::fs::file::write("/missing", bytes("x"), false);
        result[1] = mdlwr::fs::file::write("/missing", bytes("x"), true);
        size = mock::Rig::sizeOf("/missing");
    });

    CHECK_EQUAL(mdlwr::NO_ENTRY, result[0]);
    CHECK_EQUAL(mdlwr::NO_ENTRY, result[1]);
    CHECK_EQUAL(-1, size);
}

TEST(File, WriteToADirectoryFails)
{
    rig.run([&]
    {
        sys::fs::dir::make("/d");
        result[0] = mdlwr::fs::file::write("/d", bytes("x"), false);
    });

    CHECK_EQUAL(mdlwr::IS_A_DIRECTORY, result[0]);
}

TEST(File, WriteReportsAWriteThatFailedWhenTheFileIsClosed)
{
    rig.run([&]
    {
        mock::Rig::make("/a", "old");
        rig.rootFlash.failProgram = true;
        result[0] = mdlwr::fs::file::write("/a", bytes("new data"), true);
        rig.rootFlash.failProgram = false;
    });

    CHECK(rig.finished);
    CHECK_EQUAL(mdlwr::IO_ERROR, result[0]);
}

TEST(File, WriteClosesTheFileSoItCanBeWrittenAgainAndAgain)
{
    etl::string<64> content;

    rig.run([&]
    {
        mock::Rig::make("/a", "");

        // The filesystem has two slots of files.
        for(int i = 0; i < 5; i++)
            result[i % 3] = mdlwr::fs::file::write("/a", bytes("x"), true);

        content = mock::Rig::read("/a");
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(mdlwr::SUCCESS, result[1]);
    CHECK_EQUAL(mdlwr::SUCCESS, result[2]);
    STRCMP_EQUAL("xxxxx", content.c_str());
}
