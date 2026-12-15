#include "mock/Rig.hpp"
#include "mock/FakeHost.hpp"

#include <libnpos/mdlwr/program/Cp.hpp>
#include <libnpos/mdlwr/program/Mv.hpp>
#include <libnpos/mdlwr/program/Rm.hpp>
#include <libnpos/mdlwr/program/Sha256sum.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos;
using namespace npos::mdlwr::program;

// The programs run in the fiber of a port, against a real Lookup, two littlefs ports ("/" and "/ram") and the hash driver.
TEST_GROUP(MdlwrPrograms)
{
    static constexpr size_t STEPS = 4;

    mock::Rig rig;
    mock::FakeHost host;
    Cp cp;
    Mv mv;
    Rm rm;
    Sha256sum sha256sum{"/dev/hash"};

    int code[STEPS] = {-1, -1, -1, -1};
    etl::string<512> out[STEPS];

    // Runs a command line in the fiber, and keeps its exit code and what it printed.
    void step(size_t index, console::Program& program, etl::string_view args)
    {
        host.output.clear();
        program.setHost(&host);
        code[index] = program.start(args);
        out[index].assign(host.output.c_str(), host.output.size());
    }

    // A file or a directory is there (the status of opening it as a directory).
    static bool isDirectory(etl::string_view path) { return mock::Rig::kindOf(path) == sys::fs::SUCCESS; }
    static bool isFile(etl::string_view path) { return mock::Rig::kindOf(path) == sys::fs::NOT_A_DIRECTORY; }
    static bool isGone(etl::string_view path) { return mock::Rig::kindOf(path) == sys::fs::NO_ENTRY; }
};

// ----- cp

TEST(MdlwrPrograms, CpCopiesAFileAndLeavesTheOriginal)
{
    etl::string<64> copy, original;

    rig.run([&]
    {
        mock::Rig::make("/a", "hello");
        step(0, cp, "/a /b");
        copy = mock::Rig::read("/b");
        original = mock::Rig::read("/a");
    });

    CHECK(rig.finished);
    CHECK_EQUAL(0, code[0]);
    STRCMP_EQUAL("", out[0].c_str());
    STRCMP_EQUAL("hello", copy.c_str());
    STRCMP_EQUAL("hello", original.c_str());
}

TEST(MdlwrPrograms, CpResolvesPathsAgainstTheWorkingDirectory)
{
    etl::string<64> copy;

    host.cwd = "/d";
    rig.run([&]
    {
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/a", "rel");
        step(0, cp, "a ../b");
        copy = mock::Rig::read("/b");
    });

    CHECK_EQUAL(0, code[0]);
    STRCMP_EQUAL("rel", copy.c_str());
}

TEST(MdlwrPrograms, CpCopiesToAnotherFilesystem)
{
    etl::string<64> copy;

    rig.run([&]
    {
        mock::Rig::make("/a", "far");
        step(0, cp, "/a /ram/a");
        copy = mock::Rig::read("/ram/a");
    });

    CHECK_EQUAL(0, code[0]);
    STRCMP_EQUAL("far", copy.c_str());
}

TEST(MdlwrPrograms, CpDoesNotReplaceAFileThatExists)
{
    etl::string<64> kept;

    rig.run([&]
    {
        mock::Rig::make("/a", "new");
        mock::Rig::make("/b", "old");
        step(0, cp, "/a /b");
        kept = mock::Rig::read("/b");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("cp: /b: file exists\r\n", out[0].c_str());
    STRCMP_EQUAL("old", kept.c_str());
}

TEST(MdlwrPrograms, CpForceReplacesTheWholeContentOfAFile)
{
    etl::string<64> copy;

    rig.run([&]
    {
        mock::Rig::make("/a", "abc");
        mock::Rig::make("/b", "123456");
        step(0, cp, "-f /a /b");
        copy = mock::Rig::read("/b");
    });

    CHECK_EQUAL(0, code[0]);
    STRCMP_EQUAL("abc", copy.c_str());
}

TEST(MdlwrPrograms, CpOmitsADirectoryWithoutR)
{
    bool made = true;

    rig.run([&]
    {
        sys::fs::dir::make("/d");
        step(0, cp, "/d /c");
        made = not isGone("/c");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("cp: -r not specified, omitting directory /d\r\n", out[0].c_str());
    CHECK(not made);
}

TEST(MdlwrPrograms, CpWithRCopiesADirectoryWithEverythingInIt)
{
    etl::string<64> a, b;
    bool emptyDir = false;

    rig.run([&]
    {
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/a", "one");
        sys::fs::dir::make("/d/sub");
        mock::Rig::make("/d/sub/b", "two");
        sys::fs::dir::make("/d/empty");
        step(0, cp, "-r /d /c");
        a = mock::Rig::read("/c/a");
        b = mock::Rig::read("/c/sub/b");
        emptyDir = isDirectory("/c/empty");
    });

    CHECK_EQUAL(0, code[0]);
    STRCMP_EQUAL("one", a.c_str());
    STRCMP_EQUAL("two", b.c_str());
    CHECK(emptyDir);
}

TEST(MdlwrPrograms, CpDoesNotReplaceADirectoryThatExistsWithoutForce)
{
    etl::string<64> kept;

    rig.run([&]
    {
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/new", "x");
        sys::fs::dir::make("/c");
        mock::Rig::make("/c/old", "keep");
        step(0, cp, "-r /d /c");
        kept = mock::Rig::read("/c/old");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("cp: /c: file exists\r\n", out[0].c_str());
    STRCMP_EQUAL("keep", kept.c_str());
}

TEST(MdlwrPrograms, CpWithRAndForceReplacesADirectoryThatExists)
{
    etl::string<64> fresh;
    bool oldGone = false;

    rig.run([&]
    {
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/new", "fresh");
        sys::fs::dir::make("/c");
        mock::Rig::make("/c/old", "stale");
        step(0, cp, "-rf /d /c");
        fresh = mock::Rig::read("/c/new");
        oldGone = isGone("/c/old");
    });

    CHECK_EQUAL(0, code[0]);
    STRCMP_EQUAL("", out[0].c_str());
    STRCMP_EQUAL("fresh", fresh.c_str());
    CHECK(oldGone);
}

TEST(MdlwrPrograms, CpTakesTheOptionsInAnyOrderAndSeparately)
{
    bool replaced[3] = {false, false, false};

    rig.run([&]
    {
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/new", "fresh");
        sys::fs::dir::make("/c1");
        sys::fs::dir::make("/c2");
        sys::fs::dir::make("/c3");
        mock::Rig::make("/c1/old", "x");
        mock::Rig::make("/c2/old", "x");
        mock::Rig::make("/c3/old", "x");
        step(0, cp, "-fr /d /c1");
        step(1, cp, "-r -f /d /c2");
        step(2, cp, "-f -r /d /c3");
        replaced[0] = isGone("/c1/old") and isFile("/c1/new");
        replaced[1] = isGone("/c2/old") and isFile("/c2/new");
        replaced[2] = isGone("/c3/old") and isFile("/c3/new");
    });

    for(int i = 0; i < 3; i++)
    {
        CHECK_EQUAL(0, code[i]);
        CHECK(replaced[i]);
    }
}

TEST(MdlwrPrograms, CpWithForceRefusesToReplaceAFileWithADirectoryAndTheOtherWayRound)
{
    bool filesIntact = false;

    rig.run([&]
    {
        mock::Rig::make("/f", "file");
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/inside", "x");
        step(0, cp, "-rf /d /f");
        step(1, cp, "-f /f /d");
        filesIntact = isFile("/f") and isFile("/d/inside");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("cp: /f: not a directory\r\n", out[0].c_str());
    CHECK_EQUAL(1, code[1]);
    STRCMP_EQUAL("cp: /d: is a directory\r\n", out[1].c_str());
    CHECK(filesIntact);
}

TEST(MdlwrPrograms, CpWithForceDoesNotRemoveTheTargetThatHoldsTheSource)
{
    etl::string<64> kept;

    rig.run([&]
    {
        sys::fs::dir::make("/a");
        sys::fs::dir::make("/a/b");
        mock::Rig::make("/a/b/f", "precious");
        step(0, cp, "-rf /a/b /a");
        kept = mock::Rig::read("/a/b/f");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("cp: /a: invalid parameter\r\n", out[0].c_str());
    STRCMP_EQUAL("precious", kept.c_str());
}

TEST(MdlwrPrograms, CpOfAnEntryToItselfIsRefusedAndNothingIsRemoved)
{
    etl::string<64> kept;
    bool treeIntact = false;

    rig.run([&]
    {
        mock::Rig::make("/a", "keep");
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/x", "x");
        step(0, cp, "/a /a");
        step(1, cp, "-rf /d /d");
        kept = mock::Rig::read("/a");
        treeIntact = isFile("/d/x");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("cp: /a and /a are the same\r\n", out[0].c_str());
    CHECK_EQUAL(1, code[1]);
    STRCMP_EQUAL("cp: /d and /d are the same\r\n", out[1].c_str());
    STRCMP_EQUAL("keep", kept.c_str());
    CHECK(treeIntact);
}

TEST(MdlwrPrograms, CpReportsAMissingSource)
{
    rig.run([&] { step(0, cp, "/nope /b"); });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("cp: /nope: no such file or directory\r\n", out[0].c_str());
}

TEST(MdlwrPrograms, CpChecksItsArguments)
{
    rig.run([&]
    {
        step(0, cp, "");
        step(1, cp, "/a");
        step(2, cp, "/a /b /c");
        step(3, cp, "-x /a /b");
    });

    for(int i = 0; i < 3; i++)
    {
        CHECK_EQUAL(1, code[i]);
        STRCMP_EQUAL("usage: cp [-r] [-f] <source> <target>\r\n", out[i].c_str());
    }

    CHECK_EQUAL(1, code[3]);
    STRCMP_EQUAL("cp: invalid option -- 'x'\r\n", out[3].c_str());
}

TEST(MdlwrPrograms, CpTwoDashesEndTheOptions)
{
    etl::string<64> copy;

    rig.run([&]
    {
        mock::Rig::make("/-r", "dash");
        step(0, cp, "-- -r /b");
        copy = mock::Rig::read("/b");
    });

    CHECK_EQUAL(0, code[0]);
    STRCMP_EQUAL("dash", copy.c_str());
}

TEST(MdlwrPrograms, CpRefusesAPathThatIsTooLong)
{
    etl::string<npos::sys::MAX_PATH_LENGTH + 8> name("/");
    name.append(npos::sys::MAX_PATH_LENGTH + 1, 'a');
    etl::string<npos::sys::MAX_PATH_LENGTH + 16> line("/a ");
    line.append(name);

    rig.run([&] { step(0, cp, etl::string_view(line.c_str(), line.size())); });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("cp: path too long\r\n", out[0].c_str());
}

// ----- mv

TEST(MdlwrPrograms, MvMovesAFile)
{
    etl::string<64> moved;
    bool gone = false;

    rig.run([&]
    {
        mock::Rig::make("/a", "hello");
        step(0, mv, "/a /b");
        moved = mock::Rig::read("/b");
        gone = isGone("/a");
    });

    CHECK_EQUAL(0, code[0]);
    STRCMP_EQUAL("", out[0].c_str());
    STRCMP_EQUAL("hello", moved.c_str());
    CHECK(gone);
}

TEST(MdlwrPrograms, MvMovesADirectoryWithEverythingInIt)
{
    etl::string<64> a, b;
    bool gone = false;

    rig.run([&]
    {
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/a", "one");
        sys::fs::dir::make("/d/sub");
        mock::Rig::make("/d/sub/b", "two");
        step(0, mv, "/d /m");
        a = mock::Rig::read("/m/a");
        b = mock::Rig::read("/m/sub/b");
        gone = isGone("/d");
    });

    CHECK_EQUAL(0, code[0]);
    STRCMP_EQUAL("one", a.c_str());
    STRCMP_EQUAL("two", b.c_str());
    CHECK(gone);
}

TEST(MdlwrPrograms, MvMovesFilesAndDirectoriesToAnotherFilesystem)
{
    etl::string<64> file, inside;
    bool gone = false;

    rig.run([&]
    {
        mock::Rig::make("/a", "far");
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/x", "dir");
        step(0, mv, "/a /ram/a");
        step(1, mv, "/d /ram/d");
        file = mock::Rig::read("/ram/a");
        inside = mock::Rig::read("/ram/d/x");
        gone = isGone("/a") and isGone("/d");
    });

    CHECK(rig.finished);
    CHECK_EQUAL(0, code[0]);
    CHECK_EQUAL(0, code[1]);
    STRCMP_EQUAL("far", file.c_str());
    STRCMP_EQUAL("dir", inside.c_str());
    CHECK(gone);
}

TEST(MdlwrPrograms, MvDoesNotReplaceAFileThatExistsAndKeepsTheSource)
{
    etl::string<64> source, target;

    rig.run([&]
    {
        mock::Rig::make("/a", "new");
        mock::Rig::make("/b", "old");
        step(0, mv, "/a /b");
        source = mock::Rig::read("/a");
        target = mock::Rig::read("/b");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("mv: /b: file exists\r\n", out[0].c_str());
    STRCMP_EQUAL("new", source.c_str());
    STRCMP_EQUAL("old", target.c_str());
}

TEST(MdlwrPrograms, MvDoesNotReplaceADirectoryThatExistsAndKeepsTheSource)
{
    bool intact = false;

    rig.run([&]
    {
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/new", "x");
        sys::fs::dir::make("/m");
        mock::Rig::make("/m/old", "x");
        step(0, mv, "/d /m");
        intact = isFile("/d/new") and isFile("/m/old");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("mv: /m: file exists\r\n", out[0].c_str());
    CHECK(intact);
}

TEST(MdlwrPrograms, MvForceReplacesTheWholeContentOfAFile)
{
    etl::string<64> target;
    bool gone = false;

    rig.run([&]
    {
        mock::Rig::make("/a", "abc");
        mock::Rig::make("/b", "123456");
        step(0, mv, "-f /a /b");
        target = mock::Rig::read("/b");
        gone = isGone("/a");
    });

    CHECK_EQUAL(0, code[0]);
    STRCMP_EQUAL("abc", target.c_str());
    CHECK(gone);
}

TEST(MdlwrPrograms, MvForceReplacesADirectory)
{
    etl::string<64> fresh;
    bool oldGone = false;

    rig.run([&]
    {
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/new", "fresh");
        sys::fs::dir::make("/m");
        mock::Rig::make("/m/old", "stale");
        step(0, mv, "-f /d /m");
        fresh = mock::Rig::read("/m/new");
        oldGone = isGone("/m/old") and isGone("/d");
    });

    CHECK_EQUAL(0, code[0]);
    STRCMP_EQUAL("fresh", fresh.c_str());
    CHECK(oldGone);
}

TEST(MdlwrPrograms, MvOfAnEntryToItselfIsRefusedAndNothingIsRemoved)
{
    etl::string<64> kept;
    bool treeIntact = false;

    rig.run([&]
    {
        mock::Rig::make("/a", "keep");
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/x", "x");
        step(0, mv, "/a /a");
        step(1, mv, "-f /d /d");
        kept = mock::Rig::read("/a");
        treeIntact = isFile("/d/x");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("mv: /a and /a are the same\r\n", out[0].c_str());
    CHECK_EQUAL(1, code[1]);
    STRCMP_EQUAL("keep", kept.c_str());
    CHECK(treeIntact);
}

TEST(MdlwrPrograms, MvWithForceDoesNotRemoveTheTargetThatHoldsTheSource)
{
    etl::string<64> kept;

    rig.run([&]
    {
        sys::fs::dir::make("/a");
        sys::fs::dir::make("/a/b");
        mock::Rig::make("/a/b/f", "precious");
        step(0, mv, "-f /a/b /a");
        kept = mock::Rig::read("/a/b/f");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("mv: /a: invalid parameter\r\n", out[0].c_str());
    STRCMP_EQUAL("precious", kept.c_str());
}

TEST(MdlwrPrograms, MvReportsAMissingSourceAndChecksItsArguments)
{
    rig.run([&]
    {
        step(0, mv, "/nope /b");
        step(1, mv, "/a");
        step(2, mv, "-r /a /b");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("mv: /nope: no such file or directory\r\n", out[0].c_str());
    CHECK_EQUAL(1, code[1]);
    STRCMP_EQUAL("usage: mv [-f] <source> <target>\r\n", out[1].c_str());
    CHECK_EQUAL(1, code[2]);
    STRCMP_EQUAL("mv: invalid option -- 'r'\r\n", out[2].c_str());
}

// ----- rm

TEST(MdlwrPrograms, RmRemovesFiles)
{
    bool gone = false;

    rig.run([&]
    {
        mock::Rig::make("/a", "x");
        mock::Rig::make("/b", "x");
        mock::Rig::make("/keep", "x");
        step(0, rm, "/a /b");
        gone = isGone("/a") and isGone("/b") and isFile("/keep");
    });

    CHECK_EQUAL(0, code[0]);
    STRCMP_EQUAL("", out[0].c_str());
    CHECK(gone);
}

TEST(MdlwrPrograms, RmRefusesADirectoryWithoutR)
{
    bool intact = false;

    rig.run([&]
    {
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/x", "x");
        step(0, rm, "/d");
        step(1, rm, "-f /d");
        intact = isFile("/d/x");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("rm: /d: is a directory\r\n", out[0].c_str());
    CHECK_EQUAL(1, code[1]);
    CHECK(intact);
}

TEST(MdlwrPrograms, RmWithRRemovesADirectoryWithEverythingInIt)
{
    bool gone = false;

    rig.run([&]
    {
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/a", "x");
        sys::fs::dir::make("/d/sub");
        mock::Rig::make("/d/sub/b", "x");
        step(0, rm, "-r /d");
        gone = isGone("/d");
    });

    CHECK_EQUAL(0, code[0]);
    CHECK(gone);
}

TEST(MdlwrPrograms, RmTakesTheOptionsTogetherAndSeparately)
{
    bool gone[3] = {false, false, false};

    rig.run([&]
    {
        sys::fs::dir::make("/d1");
        sys::fs::dir::make("/d2");
        sys::fs::dir::make("/d3");
        mock::Rig::make("/d1/x", "x");
        mock::Rig::make("/d2/x", "x");
        mock::Rig::make("/d3/x", "x");
        step(0, rm, "-rf /d1");
        step(1, rm, "-fr /d2");
        step(2, rm, "-r -f /d3");
        gone[0] = isGone("/d1");
        gone[1] = isGone("/d2");
        gone[2] = isGone("/d3");
    });

    for(int i = 0; i < 3; i++)
    {
        CHECK_EQUAL(0, code[i]);
        CHECK(gone[i]);
    }
}

TEST(MdlwrPrograms, RmReportsAMissingPathAndForceIgnoresIt)
{
    rig.run([&]
    {
        step(0, rm, "/nope");
        step(1, rm, "-f /nope");
        step(2, rm, "-rf /nope");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("rm: /nope: no such file or directory\r\n", out[0].c_str());
    CHECK_EQUAL(0, code[1]);
    STRCMP_EQUAL("", out[1].c_str());
    CHECK_EQUAL(0, code[2]);
}

TEST(MdlwrPrograms, RmGoesOnWithTheOtherPathsAfterAFailure)
{
    bool gone = false;

    rig.run([&]
    {
        mock::Rig::make("/a", "x");
        step(0, rm, "/nope /a");
        gone = isGone("/a");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("rm: /nope: no such file or directory\r\n", out[0].c_str());
    CHECK(gone);
}

TEST(MdlwrPrograms, RmNeverRemovesTheRoot)
{
    bool intact = false;

    rig.run([&]
    {
        mock::Rig::make("/a", "x");
        step(0, rm, "-rf /");
        step(1, rm, "-r /.");
        intact = isFile("/a");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("rm: refusing to remove '/'\r\n", out[0].c_str());
    CHECK_EQUAL(1, code[1]);
    CHECK(intact);
}

TEST(MdlwrPrograms, RmResolvesRelativePathsAndWorksOnAnotherFilesystem)
{
    bool gone = false;

    host.cwd = "/ram";
    rig.run([&]
    {
        sys::fs::dir::make("/ram/d");
        mock::Rig::make("/ram/d/x", "x");
        mock::Rig::make("/ram/f", "x");
        step(0, rm, "-r d f");
        gone = isGone("/ram/d") and isGone("/ram/f");
    });

    CHECK_EQUAL(0, code[0]);
    CHECK(gone);
}

TEST(MdlwrPrograms, RmChecksItsArguments)
{
    rig.run([&]
    {
        step(0, rm, "");
        step(1, rm, "-rf");
        step(2, rm, "-z /a");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("usage: rm [-r] [-f] <path>...\r\n", out[0].c_str());
    CHECK_EQUAL(1, code[1]);
    STRCMP_EQUAL("usage: rm [-r] [-f] <path>...\r\n", out[1].c_str());
    CHECK_EQUAL(1, code[2]);
    STRCMP_EQUAL("rm: invalid option -- 'z'\r\n", out[2].c_str());
}

// ----- sha256sum

TEST(MdlwrPrograms, Sha256sumPrintsTheDigestAndTheNameAsTyped)
{
    host.cwd = "/d";
    rig.run([&]
    {
        sys::fs::dir::make("/d");
        mock::Rig::make("/d/f", "data");
        step(0, sha256sum, "f /d/f");
    });

    CHECK_EQUAL(0, code[0]);
    etl::string<512> digest;

    for(int i = 0; i < 32; i++)
        digest.append("ab");

    etl::string<512> expected(digest);
    expected.append("  f\r\n");
    expected.append(digest);
    expected.append("  /d/f\r\n");
    STRCMP_EQUAL(expected.c_str(), out[0].c_str());
}

TEST(MdlwrPrograms, Sha256sumGoesOnAfterAFileThatFailed)
{
    rig.run([&]
    {
        sys::fs::dir::make("/d");
        mock::Rig::make("/ok", "data");
        step(0, sha256sum, "/nope /d /ok");
    });

    CHECK_EQUAL(1, code[0]);
    CHECK(out[0].find("sha256sum: /nope: no such file or directory\r\n") != etl::string<512>::npos);
    CHECK(out[0].find("sha256sum: /d: is a directory\r\n") != etl::string<512>::npos);
    CHECK(out[0].find("  /ok\r\n") != etl::string<512>::npos);
}

TEST(MdlwrPrograms, Sha256sumReportsAMissingDevice)
{
    Sha256sum missing("/dev/none");

    rig.run([&]
    {
        mock::Rig::make("/f", "data");
        step(0, missing, "/f");
    });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("sha256sum: /f: no such device\r\n", out[0].c_str());
}

TEST(MdlwrPrograms, Sha256sumNeedsAFile)
{
    rig.run([&] { step(0, sha256sum, ""); });

    CHECK_EQUAL(1, code[0]);
    STRCMP_EQUAL("usage: sha256sum <file>...\r\n", out[0].c_str());
}

TEST(MdlwrPrograms, ProgramsRefuseToRunWithoutAHost)
{
    CHECK_EQUAL(1, cp.start("/a /b"));
    CHECK_EQUAL(1, mv.start("/a /b"));
    CHECK_EQUAL(1, rm.start("/a"));
    CHECK_EQUAL(1, sha256sum.start("/a"));
}

TEST(MdlwrPrograms, HaveNamesAndDescriptionsForTheHelp)
{
    CHECK(cp.getName() == "cp");
    CHECK(mv.getName() == "mv");
    CHECK(rm.getName() == "rm");
    CHECK(sha256sum.getName() == "sha256sum");
    CHECK(cp.getDescription().find("cp") == 0);
    CHECK(sha256sum.getDescription().find("sha256sum") == 0);
}
