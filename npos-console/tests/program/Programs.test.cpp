#include "mock/ProgramRig.hpp"

#include <libnpos/console/program/Cat.hpp>
#include <libnpos/console/program/Cd.hpp>
#include <libnpos/console/program/Date.hpp>
#include <libnpos/console/program/Echo.hpp>
#include <libnpos/console/program/Hexdump.hpp>
#include <libnpos/console/program/Ls.hpp>
#include <libnpos/console/program/Mkdir.hpp>
#include <libnpos/console/program/Ps.hpp>
#include <libnpos/console/program/PsPorts.hpp>
#include <libnpos/console/program/Pwd.hpp>
#include <libnpos/console/program/Random.hpp>
#include <libnpos/console/program/Rm.hpp>
#include <libnpos/console/program/Rmdir.hpp>
#include <libnpos/console/program/Touch.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos::console::program;
using mock::Step;

// The programs run in the fiber of a port, against a real Lookup, a littlefs port on a RAM flash and a clock driver.
TEST_GROUP(Programs)
{
    mock::ProgramRig rig;

    Cat cat;
    Cd cd;
    Date date{"/dev/rtc"};
    Echo echo;
    Hexdump hexdump;
    Ls ls;
    Mkdir mkdir;
    Pwd pwd;
    Random random;
    Rm rm;
    Rmdir rmdir;
    Touch touch;
};

TEST(Programs, HaveNamesAndDescriptionsForTheHelp)
{
    CHECK(cat.getName() == "cat");
    CHECK(cd.getName() == "cd");
    CHECK(date.getName() == "date");
    CHECK(echo.getName() == "echo");
    CHECK(hexdump.getName() == "hexdump");
    CHECK(ls.getName() == "ls");
    CHECK(mkdir.getName() == "mkdir");
    CHECK(pwd.getName() == "pwd");
    CHECK(random.getName() == "random");
    CHECK(rm.getName() == "rm");
    CHECK(rmdir.getName() == "rmdir");
    CHECK(touch.getName() == "touch");

    CHECK(not cat.getDescription().empty());
    CHECK(cat.getDescription().find("cat") == 0);
}

TEST(Programs, RefuseToRunWithoutAHost)
{
    CHECK_EQUAL(1, cat.start("a"));
    CHECK_EQUAL(1, ls.start(""));
    CHECK_EQUAL(1, pwd.start(""));
    CHECK_EQUAL(1, date.start(""));
}

TEST(Programs, PwdPrintsTheWorkingDirectory)
{
    Step steps[] = {{&pwd, ""}};
    rig.host.cwd = "/some/dir";

    rig.run(steps);

    CHECK_EQUAL(0, rig.outcomes[0].code);
    STRCMP_EQUAL("/some/dir\r\n", rig.outcomes[0].output.c_str());
}

TEST(Programs, EchoPrintsItsArguments)
{
    Step steps[] = {{&echo, "  hello   world  "}};

    rig.run(steps);

    CHECK_EQUAL(0, rig.outcomes[0].code);
    STRCMP_EQUAL("hello   world\r\n", rig.outcomes[0].output.c_str());
}

TEST(Programs, EchoWritesToAFileAndCatReadsItBack)
{
    Step steps[] = {{&echo, "hello > /a.txt"}, {&cat, "/a.txt"}};

    rig.run(steps);

    CHECK_EQUAL(0, rig.outcomes[0].code);
    STRCMP_EQUAL("", rig.outcomes[0].output.c_str());
    CHECK_EQUAL(0, rig.outcomes[1].code);
    STRCMP_EQUAL("hello\n", rig.outcomes[1].output.c_str());
}

TEST(Programs, EchoTruncatesWithOneArrowAndAppendsWithTwo)
{
    Step steps[] = {{&echo, "one > /a.txt"}, {&echo, "two >> /a.txt"}, {&cat, "/a.txt"}, {&echo, "three > /a.txt"}, {&cat, "/a.txt"}};

    rig.run(steps);

    STRCMP_EQUAL("one\ntwo\n", rig.outcomes[2].output.c_str());
    STRCMP_EQUAL("three\n", rig.outcomes[4].output.c_str());
}

TEST(Programs, EchoNeedsAFileAfterTheArrow)
{
    Step steps[] = {{&echo, "hello >"}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[0].code);
    STRCMP_EQUAL("usage: echo <text> [> | >> <file>]\r\n", rig.outcomes[0].output.c_str());
}

TEST(Programs, CatPrintsAFileLongerThanItsBuffer)
{
    Step steps[] = {{&random, "150 > /r.bin"}, {&ls, "/"}, {&cat, "/r.bin"}};

    rig.run(steps);

    CHECK(rig.outcomes[1].output.find("       150 r.bin\r\n") != etl::string<2048>::npos);
    CHECK_EQUAL(0, rig.outcomes[2].code);
    CHECK_EQUAL(150, rig.outcomes[2].output.size());
}

TEST(Programs, CatReportsAMissingFile)
{
    Step steps[] = {{&cat, "/missing"}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[0].code);
    STRCMP_EQUAL("cat: /missing: no such file or directory\r\n", rig.outcomes[0].output.c_str());
}

TEST(Programs, CatNeedsAFileName)
{
    Step steps[] = {{&cat, ""}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[0].code);
    STRCMP_EQUAL("usage: cat <file>\r\n", rig.outcomes[0].output.c_str());
}

TEST(Programs, CatRefusesADirectory)
{
    Step steps[] = {{&mkdir, "/d"}, {&cat, "/d"}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[1].code);
    CHECK(rig.outcomes[1].output.find("cat: /d: ") == 0);
}

TEST(Programs, CatReadsAFileRelativeToTheWorkingDirectory)
{
    Step steps[] = {{&mkdir, "/d"}, {&echo, "inside > /d/f.txt"}, {&cd, "/d"}, {&cat, "f.txt"}};

    rig.run(steps);

    CHECK_EQUAL(0, rig.outcomes[3].code);
    STRCMP_EQUAL("inside\n", rig.outcomes[3].output.c_str());
}

TEST(Programs, PathThatIsTooLongIsRefused)
{
    etl::string<npos::sys::MAX_PATH_LENGTH + 8> name("/");
    name.append(npos::sys::MAX_PATH_LENGTH + 1, 'a');
    Step steps[] = {{&cat, name.c_str()}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[0].code);
    STRCMP_EQUAL("cat: path too long\r\n", rig.outcomes[0].output.c_str());
}

TEST(Programs, MkdirCreatesADirectoryThatLsShows)
{
    Step steps[] = {{&mkdir, "/a"}, {&ls, "/"}};

    rig.run(steps);

    CHECK_EQUAL(0, rig.outcomes[0].code);
    STRCMP_EQUAL("     <dir> a/\r\n", rig.outcomes[1].output.c_str());
}

TEST(Programs, MkdirReportsAnExistingDirectoryAndMissingArgument)
{
    Step steps[] = {{&mkdir, "/a"}, {&mkdir, "/a"}, {&mkdir, ""}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[1].code);
    STRCMP_EQUAL("mkdir: /a: file exists\r\n", rig.outcomes[1].output.c_str());
    CHECK_EQUAL(1, rig.outcomes[2].code);
    STRCMP_EQUAL("usage: mkdir <dir>\r\n", rig.outcomes[2].output.c_str());
}

TEST(Programs, TouchCreatesAnEmptyFileAndKeepsAnExistingOne)
{
    Step steps[] = {{&echo, "data > /f"}, {&touch, "/f"}, {&touch, "/empty"}, {&ls, "/"}};

    rig.run(steps);

    CHECK_EQUAL(0, rig.outcomes[1].code);
    CHECK_EQUAL(0, rig.outcomes[2].code);
    CHECK(rig.outcomes[3].output.find("         5 f\r\n") != etl::string<2048>::npos);
    CHECK(rig.outcomes[3].output.find("         0 empty\r\n") != etl::string<2048>::npos);
}

TEST(Programs, TouchNeedsAFileName)
{
    Step steps[] = {{&touch, ""}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[0].code);
    STRCMP_EQUAL("usage: touch <file>\r\n", rig.outcomes[0].output.c_str());
}

TEST(Programs, LsListsFilesWithSizesAndDirectoriesWithASlash)
{
    Step steps[] = {{&mkdir, "/dir"}, {&echo, "abc > /file"}, {&ls, ""}};

    rig.run(steps);

    CHECK_EQUAL(0, rig.outcomes[2].code);
    CHECK(rig.outcomes[2].output.find("     <dir> dir/\r\n") != etl::string<2048>::npos);
    CHECK(rig.outcomes[2].output.find("         4 file\r\n") != etl::string<2048>::npos);
    CHECK(rig.outcomes[2].output.find("\r\n.") == etl::string<2048>::npos);
}

TEST(Programs, LsReportsAMissingDirectoryAndAFile)
{
    Step steps[] = {{&ls, "/nope"}, {&touch, "/f"}, {&ls, "/f"}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[0].code);
    STRCMP_EQUAL("ls: /nope: no such file or directory\r\n", rig.outcomes[0].output.c_str());
    CHECK_EQUAL(1, rig.outcomes[2].code);
    STRCMP_EQUAL("ls: /f: not a directory\r\n", rig.outcomes[2].output.c_str());
}

TEST(Programs, CdChangesTheDirectoryOnlyWhenItExists)
{
    Step steps[] = {{&mkdir, "/d"}, {&cd, "/d"}, {&cd, "/nope"}, {&cd, ".."}, {&cd, ""}};

    rig.run(steps);

    CHECK_EQUAL(0, rig.outcomes[1].code);
    CHECK_EQUAL(1, rig.outcomes[2].code);
    STRCMP_EQUAL("cd: /nope: no such file or directory\r\n", rig.outcomes[2].output.c_str());
    CHECK_EQUAL(0, rig.outcomes[3].code);
    CHECK(rig.host.cwd == "/");
}

TEST(Programs, CdKeepsTheDirectoryWhenItFails)
{
    Step steps[] = {{&mkdir, "/d"}, {&cd, "/d"}, {&cd, "/nope"}};

    rig.run(steps);

    CHECK(rig.host.cwd == "/d");
}

TEST(Programs, CdRefusesAFile)
{
    Step steps[] = {{&touch, "/f"}, {&cd, "/f"}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[1].code);
    CHECK(rig.host.cwd == "/");
}

TEST(Programs, MkdirWorksRelativeToTheWorkingDirectory)
{
    Step steps[] = {{&mkdir, "/d"}, {&cd, "/d"}, {&mkdir, "sub"}, {&ls, "/d"}};

    rig.run(steps);

    STRCMP_EQUAL("     <dir> sub/\r\n", rig.outcomes[3].output.c_str());
}

TEST(Programs, RmRemovesAFileButNotADirectory)
{
    Step steps[] = {{&touch, "/f"}, {&mkdir, "/d"}, {&rm, "/d"}, {&rm, "/f"}, {&rm, "/f"}, {&rm, ""}, {&rm, "/a /b"}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[2].code);
    STRCMP_EQUAL("rm: /d: is a directory\r\n", rig.outcomes[2].output.c_str());
    CHECK_EQUAL(0, rig.outcomes[3].code);
    CHECK_EQUAL(1, rig.outcomes[4].code);
    STRCMP_EQUAL("rm: /f: no such file or directory\r\n", rig.outcomes[4].output.c_str());
    STRCMP_EQUAL("usage: rm <path>\r\n", rig.outcomes[5].output.c_str());
    STRCMP_EQUAL("usage: rm <path>\r\n", rig.outcomes[6].output.c_str());
}

TEST(Programs, RmdirRemovesAnEmptyDirectoryOnly)
{
    Step steps[] = {{&mkdir, "/d"}, {&touch, "/d/f"}, {&rmdir, "/d"}, {&rm, "/d/f"}, {&rmdir, "/d"}, {&touch, "/f"}, {&rmdir, "/f"}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[2].code);
    STRCMP_EQUAL("rmdir: /d: not empty\r\n", rig.outcomes[2].output.c_str());
    CHECK_EQUAL(0, rig.outcomes[4].code);
    CHECK_EQUAL(1, rig.outcomes[6].code);
    STRCMP_EQUAL("rmdir: /f: not a directory\r\n", rig.outcomes[6].output.c_str());
}

TEST(Programs, HexdumpShowsOffsetsBytesAndAscii)
{
    Step steps[] = {{&echo, "Hello, hexdump > /h"}, {&hexdump, "/h"}};

    rig.run(steps);

    CHECK_EQUAL(0, rig.outcomes[1].code);
    STRCMP_EQUAL(
        "00000000  48 65 6c 6c 6f 2c 20 68  65 78 64 75 6d 70 0a     |Hello, hexdump.|\r\n"
        "0000000f\r\n",
        rig.outcomes[1].output.c_str());
}

TEST(Programs, HexdumpPadsTheLastLine)
{
    Step steps[] = {{&echo, "abc > /h"}, {&hexdump, "/h"}};

    rig.run(steps);

    STRCMP_EQUAL(
        "00000000  61 62 63 0a                                       |abc.|\r\n"
        "00000004\r\n",
        rig.outcomes[1].output.c_str());
}

TEST(Programs, HexdumpReportsAMissingFileAndNeedsAName)
{
    Step steps[] = {{&hexdump, "/nope"}, {&hexdump, ""}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[0].code);
    STRCMP_EQUAL("hexdump: /nope: no such file or directory\r\n", rig.outcomes[0].output.c_str());
    STRCMP_EQUAL("usage: hexdump <file>\r\n", rig.outcomes[1].output.c_str());
}

TEST(Programs, RandomPrintsHexLines)
{
    Step steps[] = {{&random, "40"}};

    rig.run(steps);

    CHECK_EQUAL(0, rig.outcomes[0].code);
    // 40 bytes: a line of 32 and a line of 8, two characters a byte.
    CHECK_EQUAL((64 + 2) + (16 + 2), rig.outcomes[0].output.size());
}

TEST(Programs, RandomGivesOtherBytesInTheNextRun)
{
    Step steps[] = {{&random, "8"}, {&random, "8"}};

    rig.run(steps);

    CHECK(rig.outcomes[0].output != rig.outcomes[1].output);
}

TEST(Programs, RandomWritesToAFileAndAppends)
{
    Step steps[] = {{&random, "100 > /r"}, {&random, "28 >> /r"}, {&hexdump, "/r"}};

    rig.run(steps);

    CHECK_EQUAL(0, rig.outcomes[0].code);
    CHECK_EQUAL(0, rig.outcomes[1].code);
    // The last line of a hexdump is the size: 128 bytes.
    CHECK(rig.outcomes[2].output.find("00000080\r\n") != etl::string<2048>::npos);
}

TEST(Programs, RandomChecksItsArguments)
{
    Step steps[] = {{&random, ""}, {&random, "abc"}, {&random, "5 >"}};

    rig.run(steps);

    for(int i = 0; i < 3; i++)
    {
        CHECK_EQUAL(1, rig.outcomes[i].code);
        STRCMP_EQUAL("usage: random <size> [> | >> <file>]\r\n", rig.outcomes[i].output.c_str());
    }
}

TEST(Programs, DatePrintsTheTimeOfTheClock)
{
    Step steps[] = {{&date, ""}};

    rig.run(steps);

    CHECK_EQUAL(0, rig.outcomes[0].code);
    STRCMP_EQUAL("2026-09-29 12:50:24\r\n", rig.outcomes[0].output.c_str());
}

TEST(Programs, DateSetsTheClockAndTheClockKeepsIt)
{
    Step steps[] = {{&date, "-s 2027-01-02 03:04:05"}, {&date, ""}};

    rig.run(steps);

    CHECK_EQUAL(0, rig.outcomes[0].code);
    STRCMP_EQUAL("2027-01-02 03:04:05\r\n", rig.outcomes[0].output.c_str());
    STRCMP_EQUAL("2027-01-02 03:04:05\r\n", rig.outcomes[1].output.c_str());
    CHECK_EQUAL(27, rig.rtc.date.year);
}

TEST(Programs, DateClosesTheClockSoItCanBeUsedAgain)
{
    Step steps[] = {{&date, ""}, {&date, ""}, {&date, ""}};

    rig.run(steps);

    for(int i = 0; i < 3; i++)
        CHECK_EQUAL(0, rig.outcomes[i].code);
}

TEST(Programs, DateChecksItsArguments)
{
    Step steps[] = {{&date, "-s"}, {&date, "-s tomorrow"}, {&date, "today"}};

    rig.run(steps);

    for(int i = 0; i < 3; i++)
    {
        CHECK_EQUAL(1, rig.outcomes[i].code);
        STRCMP_EQUAL("usage: date [-s YYYY-MM-DD [HH:MM[:SS]]]\r\n", rig.outcomes[i].output.c_str());
    }
}

TEST(Programs, DateReportsADateTheClockCannotHold)
{
    Step steps[] = {{&date, "-s 1990-01-01"}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[0].code);
    STRCMP_EQUAL("date: date out of the supported range\r\n", rig.outcomes[0].output.c_str());
}

TEST(Programs, DateReportsAClockThatDoesNotExist)
{
    Date missing("/dev/none");
    Step steps[] = {{&missing, ""}};

    rig.run(steps);

    CHECK_EQUAL(1, rig.outcomes[0].code);
    STRCMP_EQUAL("date: /dev/none: no such device\r\n", rig.outcomes[0].output.c_str());
}

#ifdef NPOS_KERNEL_STATS
namespace
{
    struct PsRun
    {
        Ps* ps;
        mock::FakeHost* host;
        int code;
    };

    void runPs(void* arg)
    {
        auto* run = static_cast<PsRun*>(arg);
        run->ps->setHost(run->host);
        run->code = run->ps->start("");
        npos::kernel::nps::Scheduler::stop();
    }

    void finishAtOnce(void*) {}
}

TEST(Programs, PsListsTheFibersOfTheScheduler)
{
    mock::FakeTickSource tickSource;
    npos::kernel::nps::SchedulerStatic<2> scheduler(tickSource);
    mock::FakeHost host;
    Ps ps;
    PsRun run{&ps, &host, -1};

    npos::kernel::nps::FiberStatic<1024> shell("shell", runPs, &run, 1);
    npos::kernel::nps::FiberStatic<1024> brief("brief", finishAtOnce, nullptr, 2);
    scheduler.add(shell);
    scheduler.add(brief);

    scheduler.run();

    CHECK_EQUAL(0, run.code);
    CHECK(host.output.find("NAME") == 0);
    CHECK(host.output.find("shell") != etl::istring::npos);
    CHECK(host.output.find("brief") != etl::istring::npos);
    CHECK(host.output.find("FINISHED") != etl::istring::npos);
    CHECK(host.output.find("idle") != etl::istring::npos);
    CHECK(host.output.find("up: ") != etl::istring::npos);
}
#endif
