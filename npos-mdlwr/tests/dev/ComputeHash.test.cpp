#include "mock/Rig.hpp"

#include <libnpos/mdlwr/Api.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos;
using mock::FakeHash;

// computeHash in the fiber of a port, with the hash driver on a FakeHash: the digest is not checked, the order and the
// sizes of the chunks are.
namespace
{
    constexpr size_t CHUNK = 256;
    constexpr const char* PATH = "/f.bin";
}

TEST_GROUP(ComputeHash)
{
    mock::Rig rig;
    mdlwr::Status status[2] = {mdlwr::SYSTEM_ERROR, mdlwr::SYSTEM_ERROR};
    sys::dev::Sha256 sha;
    sys::fs::Status reopened = sys::fs::SYSTEM_ERROR;

    // Makes the file (if size is not negative) and computes its hash `runs` times.
    void compute(long size, unsigned runs = 1, const char* device = "/dev/hash")
    {
        rig.run([&]
        {
            if(size >= 0)
                mock::Rig::makePattern(PATH, static_cast<size_t>(size));

            for(unsigned run = 0; run < runs; run++)
                status[run] = mdlwr::dev::computeHash(device, PATH, sha);

            // The filesystem has two slots of files, a file that stayed open would show here after a few runs.
            reopened = mock::Rig::kindOf(PATH);
        });

        CHECK(rig.finished);
    }

    void checkCall(size_t index, FakeHash::Call::Kind kind, size_t size)
    {
        CHECK(index < rig.fakeHash.calls.size());
        CHECK_EQUAL(kind, rig.fakeHash.calls[index].kind);
        CHECK_EQUAL(size, rig.fakeHash.calls[index].size);
    }

    // The hash got the whole file, in the order of the file.
    void checkFed(size_t size)
    {
        CHECK_EQUAL(size, rig.fakeHash.fed.size());

        for(size_t i = 0; i < rig.fakeHash.fed.size(); i++)
            CHECK_EQUAL(mock::Rig::byteAt(i), rig.fakeHash.fed[i]);
    }
};

TEST(ComputeHash, AnEmptyFileIsFinishedByAnEmptyLastChunk)
{
    compute(0);

    CHECK_EQUAL(mdlwr::SUCCESS, status[0]);
    CHECK_EQUAL(1, rig.fakeHash.calls.size());
    checkCall(0, FakeHash::Call::END, 0);
    CHECK_EQUAL(FakeHash::DIGEST_BYTE, sha[0]);
}

TEST(ComputeHash, ASmallFileGoesInOneLastChunk)
{
    compute(100);

    CHECK_EQUAL(mdlwr::SUCCESS, status[0]);
    CHECK_EQUAL(1, rig.fakeHash.calls.size());
    checkCall(0, FakeHash::Call::END, 100);
    checkFed(100);
}

TEST(ComputeHash, AFileOfExactlyOneChunkIsTheLastChunk)
{
    compute(CHUNK);

    CHECK_EQUAL(mdlwr::SUCCESS, status[0]);
    CHECK_EQUAL(1, rig.fakeHash.calls.size());
    checkCall(0, FakeHash::Call::END, CHUNK);
}

TEST(ComputeHash, TheLastChunkIsNeverAccumulated)
{
    compute(CHUNK + 1);

    CHECK_EQUAL(mdlwr::SUCCESS, status[0]);
    CHECK_EQUAL(2, rig.fakeHash.calls.size());
    checkCall(0, FakeHash::Call::ACCUMULATE, CHUNK);
    checkCall(1, FakeHash::Call::END, 1);
    checkFed(CHUNK + 1);
}

TEST(ComputeHash, AFileOfWholeChunksEndsWithAWholeChunk)
{
    compute(2 * CHUNK);

    CHECK_EQUAL(mdlwr::SUCCESS, status[0]);
    CHECK_EQUAL(2, rig.fakeHash.calls.size());
    checkCall(0, FakeHash::Call::ACCUMULATE, CHUNK);
    checkCall(1, FakeHash::Call::END, CHUNK);
}

TEST(ComputeHash, ALongFileIsAccumulatedInWholeChunksInTheOrderOfTheFile)
{
    compute(1000);

    CHECK_EQUAL(mdlwr::SUCCESS, status[0]);
    CHECK_EQUAL(4, rig.fakeHash.calls.size());
    checkCall(0, FakeHash::Call::ACCUMULATE, CHUNK);
    checkCall(1, FakeHash::Call::ACCUMULATE, CHUNK);
    checkCall(2, FakeHash::Call::ACCUMULATE, CHUNK);
    checkCall(3, FakeHash::Call::END, 1000 - 3 * CHUNK);
    checkFed(1000);
    CHECK_EQUAL(FakeHash::DIGEST_BYTE, sha[31]);
}

TEST(ComputeHash, ClosesTheFileAndTheDeviceAfterTheHash)
{
    compute(300, 2);

    CHECK_EQUAL(mdlwr::SUCCESS, status[0]);
    CHECK_EQUAL(mdlwr::SUCCESS, status[1]);
    CHECK_EQUAL(2, rig.fakeHash.initCount);
    CHECK_EQUAL(2, rig.fakeHash.deinitCount);
    CHECK_EQUAL(sys::fs::NOT_A_DIRECTORY, reopened);
}

TEST(ComputeHash, ReportsAMissingFileAndLeavesTheDeviceClosed)
{
    compute(-1, 2);

    CHECK_EQUAL(mdlwr::NO_ENTRY, status[0]);
    CHECK_EQUAL(0, rig.fakeHash.calls.size());
    // The device was opened and closed in both runs, so the second one could open it.
    CHECK_EQUAL(mdlwr::NO_ENTRY, status[1]);
    CHECK_EQUAL(2, rig.fakeHash.initCount);
    CHECK_EQUAL(2, rig.fakeHash.deinitCount);
}

TEST(ComputeHash, ReportsAMissingDeviceWithoutTouchingTheFile)
{
    compute(10, 1, "/dev/none");

    CHECK_EQUAL(mdlwr::NO_DEVICE, status[0]);
    CHECK_EQUAL(0, rig.fakeHash.calls.size());
    CHECK_EQUAL(0, rig.fakeHash.initCount);
}

TEST(ComputeHash, ReportsADirectory)
{
    rig.run([&]
    {
        sys::fs::dir::make("/d");
        status[0] = mdlwr::dev::computeHash("/dev/hash", "/d", sha);
        status[1] = mdlwr::dev::computeHash("/dev/hash", "/d", sha);
    });

    CHECK_EQUAL(mdlwr::IS_A_DIRECTORY, status[0]);
    // The device was closed after the error.
    CHECK_EQUAL(mdlwr::IS_A_DIRECTORY, status[1]);
    CHECK_EQUAL(2, rig.fakeHash.deinitCount);
}

TEST(ComputeHash, AFailedAccumulateClosesTheFileAndTheDeviceSoTheNextRunWorks)
{
    rig.fakeHash.failAccumulates = 1;

    compute(1000, 2);

    CHECK_EQUAL(mdlwr::DEVICE_ERROR, status[0]);
    CHECK_EQUAL(mdlwr::SUCCESS, status[1]);
    CHECK_EQUAL(2, rig.fakeHash.initCount);
    CHECK_EQUAL(2, rig.fakeHash.deinitCount);
    CHECK_EQUAL(sys::fs::NOT_A_DIRECTORY, reopened);
}

TEST(ComputeHash, AFailedEndClosesTheFileAndTheDevice)
{
    rig.fakeHash.failEnd = true;

    compute(50);

    CHECK_EQUAL(mdlwr::DEVICE_ERROR, status[0]);
    CHECK_EQUAL(1, rig.fakeHash.deinitCount);
    CHECK_EQUAL(sys::fs::NOT_A_DIRECTORY, reopened);
}
