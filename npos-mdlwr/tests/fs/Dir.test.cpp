#include "mock/Rig.hpp"

#include <libnpos/mdlwr/Api.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos;

// count, copy, move and remove of directories, on two littlefs ports ("/" and "/ram") that have two slots of open
// directories each. A tree deeper than that is handled, because only one directory is open at a time.
TEST_GROUP(Dir)
{
    mock::Rig rig;
    mdlwr::Status result[3] = {mdlwr::SYSTEM_ERROR, mdlwr::SYSTEM_ERROR, mdlwr::SYSTEM_ERROR};

    // What a tree made by makeTree() holds, as it is seen from its base.
    struct Tree
    {
        etl::string<64> a = "?";
        long emptySize = -2;
        etl::string<64> b = "?";
        etl::string<64> c = "?";
        sys::fs::Status emptyDir = sys::fs::SYSTEM_ERROR;
        sys::fs::Status base = sys::fs::SYSTEM_ERROR;
    };

    static etl::string_view view(etl::istring& text, etl::string_view base, const char* tail)
    {
        text.assign(base.data(), base.size());
        text.append(tail);
        return etl::string_view(text.c_str(), text.size());
    }

    // base/a.txt "one", base/empty.txt "", base/sub/b.txt "two", base/sub/deep/c.txt "three", base/emptydir/
    static void makeTree(etl::string_view base)
    {
        etl::string<64> text;

        sys::fs::dir::make(base);
        mock::Rig::make(view(text, base, "/a.txt"), "one");
        mock::Rig::make(view(text, base, "/empty.txt"), "");
        sys::fs::dir::make(view(text, base, "/sub"));
        mock::Rig::make(view(text, base, "/sub/b.txt"), "two");
        sys::fs::dir::make(view(text, base, "/sub/deep"));
        mock::Rig::make(view(text, base, "/sub/deep/c.txt"), "three");
        sys::fs::dir::make(view(text, base, "/emptydir"));
    }

    static void inspect(etl::string_view base, Tree& tree)
    {
        etl::string<64> text;

        tree.base = mock::Rig::kindOf(base);
        tree.a = mock::Rig::read(view(text, base, "/a.txt"));
        tree.emptySize = mock::Rig::sizeOf(view(text, base, "/empty.txt"));
        tree.b = mock::Rig::read(view(text, base, "/sub/b.txt"));
        tree.c = mock::Rig::read(view(text, base, "/sub/deep/c.txt"));
        tree.emptyDir = mock::Rig::kindOf(view(text, base, "/emptydir"));
    }

    void checkWholeTree(const Tree& tree)
    {
        CHECK_EQUAL(sys::fs::SUCCESS, tree.base);
        STRCMP_EQUAL("one", tree.a.c_str());
        CHECK_EQUAL(0, tree.emptySize);
        STRCMP_EQUAL("two", tree.b.c_str());
        STRCMP_EQUAL("three", tree.c.c_str());
        CHECK_EQUAL(sys::fs::SUCCESS, tree.emptyDir);
    }
};

TEST(Dir, CountsTheEntriesOfAnEmptyDirectory)
{
    size_t count = 99;

    rig.run([&]
    {
        sys::fs::dir::make("/d");
        result[0] = mdlwr::fs::dir::count("/d", count);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(0, count);
}

TEST(Dir, CountsOnlyTheDirectEntriesFilesAndDirectoriesAlike)
{
    size_t count = 99;
    size_t inSub = 99;

    rig.run([&]
    {
        makeTree("/t");
        result[0] = mdlwr::fs::dir::count("/t", count);
        result[1] = mdlwr::fs::dir::count("/t/sub", inSub);
    });

    // a.txt, empty.txt, sub and emptydir, but not b.txt and deep that are in sub.
    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(4, count);
    CHECK_EQUAL(mdlwr::SUCCESS, result[1]);
    CHECK_EQUAL(2, inSub);
}

TEST(Dir, CountsADirectoryOfAnotherFilesystem)
{
    size_t count = 99;

    rig.run([&]
    {
        mock::Rig::make("/ram/a", "1");
        mock::Rig::make("/ram/b", "2");
        result[0] = mdlwr::fs::dir::count("/ram", count);
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(2, count);
}

TEST(Dir, CountReportsAMissingDirectoryAndAFileAndLeavesTheResult)
{
    size_t count = 99;

    rig.run([&]
    {
        mock::Rig::make("/f", "x");
        result[0] = mdlwr::fs::dir::count("/missing", count);
        result[1] = mdlwr::fs::dir::count("/f", count);
    });

    CHECK_EQUAL(mdlwr::NO_ENTRY, result[0]);
    CHECK_EQUAL(mdlwr::NOT_A_DIRECTORY, result[1]);
    CHECK_EQUAL(99, count);
}

TEST(Dir, RemovesADirectoryWithEverythingInItAndNothingElse)
{
    Tree keep;
    sys::fs::Status gone = sys::fs::SUCCESS;

    rig.run([&]
    {
        makeTree("/t");
        makeTree("/keep");
        result[0] = mdlwr::fs::dir::remove("/t");
        gone = mock::Rig::kindOf("/t");
        inspect("/keep", keep);
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(sys::fs::NO_ENTRY, gone);
    checkWholeTree(keep);
}

TEST(Dir, RemovesATreeDeeperThanTheSlotsOfDirectories)
{
    sys::fs::Status gone = sys::fs::SUCCESS;

    rig.run([&]
    {
        sys::fs::dir::make("/a");
        sys::fs::dir::make("/a/b");
        sys::fs::dir::make("/a/b/c");
        sys::fs::dir::make("/a/b/c/d");
        sys::fs::dir::make("/a/b/c/d/e");
        mock::Rig::make("/a/b/c/d/e/f.txt", "deep");
        result[0] = mdlwr::fs::dir::remove("/a");
        gone = mock::Rig::kindOf("/a");
    });

    CHECK(rig.finished);
    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(sys::fs::NO_ENTRY, gone);
}

TEST(Dir, RemovesADirectoryOfManyEntries)
{
    sys::fs::Status gone = sys::fs::SUCCESS;

    rig.run([&]
    {
        sys::fs::dir::make("/m");
        mock::Rig::make("/m/1", "x");
        mock::Rig::make("/m/2", "x");
        mock::Rig::make("/m/3", "x");
        mock::Rig::make("/m/4", "x");
        mock::Rig::make("/m/5", "x");
        mock::Rig::make("/m/6", "x");
        result[0] = mdlwr::fs::dir::remove("/m");
        gone = mock::Rig::kindOf("/m");
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(sys::fs::NO_ENTRY, gone);
}

TEST(Dir, RemovesADirectoryOfAnotherFilesystem)
{
    Tree keep;
    sys::fs::Status gone = sys::fs::SUCCESS;

    rig.run([&]
    {
        makeTree("/ram/t");
        makeTree("/t");
        result[0] = mdlwr::fs::dir::remove("/ram/t");
        gone = mock::Rig::kindOf("/ram/t");
        inspect("/t", keep);
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(sys::fs::NO_ENTRY, gone);
    checkWholeTree(keep);
}

TEST(Dir, RemoveRefusesTheRootAndAnEmptyPath)
{
    Tree keep;

    rig.run([&]
    {
        makeTree("/t");
        result[0] = mdlwr::fs::dir::remove("/");
        result[1] = mdlwr::fs::dir::remove("");
        inspect("/t", keep);
    });

    CHECK_EQUAL(mdlwr::INVALID_PARAMETER, result[0]);
    CHECK_EQUAL(mdlwr::INVALID_PARAMETER, result[1]);
    checkWholeTree(keep);
}

TEST(Dir, RemoveReportsAMissingDirectoryAndLeavesAFile)
{
    etl::string<64> content;

    rig.run([&]
    {
        mock::Rig::make("/f", "x");
        result[0] = mdlwr::fs::dir::remove("/missing");
        result[1] = mdlwr::fs::dir::remove("/f");
        content = mock::Rig::read("/f");
    });

    CHECK_EQUAL(mdlwr::NO_ENTRY, result[0]);
    CHECK_EQUAL(mdlwr::NOT_A_DIRECTORY, result[1]);
    STRCMP_EQUAL("x", content.c_str());
}

TEST(Dir, CopiesAWholeTreeAndLeavesTheOriginal)
{
    Tree copy;
    Tree original;

    rig.run([&]
    {
        makeTree("/s");
        result[0] = mdlwr::fs::dir::copy("/s", "/c");
        inspect("/c", copy);
        inspect("/s", original);
    });

    CHECK(rig.finished);
    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    checkWholeTree(copy);
    checkWholeTree(original);
}

TEST(Dir, CopiesAFileLongerThanOneChunk)
{
    long size = -2;
    etl::string<64> head;

    rig.run([&]
    {
        sys::fs::dir::make("/s");
        mock::Rig::makePattern("/s/big.bin", 700);
        result[0] = mdlwr::fs::dir::copy("/s", "/c");
        size = mock::Rig::sizeOf("/c/big.bin");
        head = mock::Rig::read("/c/big.bin");
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(700, size);

    for(size_t i = 0; i < head.size(); i++)
        CHECK_EQUAL(mock::Rig::byteAt(i), static_cast<uint8_t>(head[i]));
}

TEST(Dir, CopiesADirectoryOfManyEntriesOnceEach)
{
    size_t count = 99;
    etl::string<64> last;

    rig.run([&]
    {
        sys::fs::dir::make("/s");
        mock::Rig::make("/s/1", "one");
        mock::Rig::make("/s/2", "two");
        mock::Rig::make("/s/3", "three");
        mock::Rig::make("/s/4", "four");
        mock::Rig::make("/s/5", "five");
        mock::Rig::make("/s/6", "six");
        mock::Rig::make("/s/7", "seven");
        result[0] = mdlwr::fs::dir::copy("/s", "/c");
        result[1] = mdlwr::fs::dir::count("/c", count);
        last = mock::Rig::read("/c/7");
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    CHECK_EQUAL(7, count);
    STRCMP_EQUAL("seven", last.c_str());
}

TEST(Dir, CopiesToAnotherFilesystem)
{
    Tree copy;

    rig.run([&]
    {
        makeTree("/s");
        result[0] = mdlwr::fs::dir::copy("/s", "/ram/c");
        inspect("/ram/c", copy);
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    checkWholeTree(copy);
}

TEST(Dir, CopyDoesNotReplaceAnExistingDirectory)
{
    etl::string<64> kept;
    sys::fs::Status notCopied = sys::fs::SUCCESS;

    rig.run([&]
    {
        makeTree("/s");
        sys::fs::dir::make("/c");
        mock::Rig::make("/c/mine.txt", "keep");
        result[0] = mdlwr::fs::dir::copy("/s", "/c");
        kept = mock::Rig::read("/c/mine.txt");
        notCopied = mock::Rig::kindOf("/c/sub");
    });

    CHECK_EQUAL(mdlwr::ENTRY_EXISTS, result[0]);
    STRCMP_EQUAL("keep", kept.c_str());
    CHECK_EQUAL(sys::fs::NO_ENTRY, notCopied);
}

TEST(Dir, CopyOfAMissingDirectoryOrAFileMakesNothing)
{
    sys::fs::Status first = sys::fs::SUCCESS;
    sys::fs::Status second = sys::fs::SUCCESS;

    rig.run([&]
    {
        mock::Rig::make("/f", "x");
        result[0] = mdlwr::fs::dir::copy("/missing", "/c1");
        result[1] = mdlwr::fs::dir::copy("/f", "/c2");
        first = mock::Rig::kindOf("/c1");
        second = mock::Rig::kindOf("/c2");
    });

    CHECK_EQUAL(mdlwr::NO_ENTRY, result[0]);
    CHECK_EQUAL(mdlwr::NOT_A_DIRECTORY, result[1]);
    CHECK_EQUAL(sys::fs::NO_ENTRY, first);
    CHECK_EQUAL(sys::fs::NO_ENTRY, second);
}

TEST(Dir, CopyCannotGoIntoItself)
{
    sys::fs::Status inside = sys::fs::SUCCESS;

    rig.run([&]
    {
        makeTree("/s");
        result[0] = mdlwr::fs::dir::copy("/s", "/s/copy");
        result[1] = mdlwr::fs::dir::copy("/s", "/s");
        result[2] = mdlwr::fs::dir::copy("/", "/ram/everything");
        inside = mock::Rig::kindOf("/s/copy");
    });

    CHECK(rig.finished);
    CHECK_EQUAL(mdlwr::INVALID_PARAMETER, result[0]);
    CHECK_EQUAL(mdlwr::ENTRY_EXISTS, result[1]);
    CHECK_EQUAL(mdlwr::INVALID_PARAMETER, result[2]);
    CHECK_EQUAL(sys::fs::NO_ENTRY, inside);
}

TEST(Dir, ADirectoryWhosePathOnlyStartsLikeTheSourceIsNotInsideOfIt)
{
    Tree copy;

    rig.run([&]
    {
        makeTree("/s");
        result[0] = mdlwr::fs::dir::copy("/s", "/s2");
        inspect("/s2", copy);
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    checkWholeTree(copy);
}

TEST(Dir, CopyRefusesEmptyPaths)
{
    rig.run([&]
    {
        result[0] = mdlwr::fs::dir::copy("", "/c");
        result[1] = mdlwr::fs::dir::copy("/s", "");
    });

    CHECK_EQUAL(mdlwr::INVALID_PARAMETER, result[0]);
    CHECK_EQUAL(mdlwr::INVALID_PARAMETER, result[1]);
}

TEST(Dir, MovesADirectoryInOneFilesystemAndTheOldOneIsGone)
{
    Tree moved;
    sys::fs::Status gone = sys::fs::SUCCESS;

    rig.run([&]
    {
        makeTree("/s");
        result[0] = mdlwr::fs::dir::move("/s", "/m");
        inspect("/m", moved);
        gone = mock::Rig::kindOf("/s");
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    checkWholeTree(moved);
    CHECK_EQUAL(sys::fs::NO_ENTRY, gone);
}

TEST(Dir, MovesADirectoryToAnotherFilesystemByCopyingAndRemoving)
{
    Tree moved;
    sys::fs::Status gone = sys::fs::SUCCESS;

    rig.run([&]
    {
        makeTree("/s");
        result[0] = mdlwr::fs::dir::move("/s", "/ram/m");
        inspect("/ram/m", moved);
        gone = mock::Rig::kindOf("/s");
    });

    CHECK(rig.finished);
    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    checkWholeTree(moved);
    CHECK_EQUAL(sys::fs::NO_ENTRY, gone);
}

TEST(Dir, MovesADirectoryFromAnotherFilesystemBack)
{
    Tree moved;
    sys::fs::Status gone = sys::fs::SUCCESS;

    rig.run([&]
    {
        makeTree("/ram/s");
        result[0] = mdlwr::fs::dir::move("/ram/s", "/m");
        inspect("/m", moved);
        gone = mock::Rig::kindOf("/ram/s");
    });

    CHECK_EQUAL(mdlwr::SUCCESS, result[0]);
    checkWholeTree(moved);
    CHECK_EQUAL(sys::fs::NO_ENTRY, gone);
}

TEST(Dir, MoveDoesNotReplaceAnExistingDirectoryAndKeepsTheSource)
{
    Tree source;
    etl::string<64> kept;

    rig.run([&]
    {
        makeTree("/s");
        sys::fs::dir::make("/m");
        mock::Rig::make("/m/mine.txt", "keep");
        sys::fs::dir::make("/ram/m");
        result[0] = mdlwr::fs::dir::move("/s", "/m");
        result[1] = mdlwr::fs::dir::move("/s", "/ram/m");
        inspect("/s", source);
        kept = mock::Rig::read("/m/mine.txt");
    });

    CHECK_EQUAL(mdlwr::ENTRY_EXISTS, result[0]);
    CHECK_EQUAL(mdlwr::ENTRY_EXISTS, result[1]);
    checkWholeTree(source);
    STRCMP_EQUAL("keep", kept.c_str());
}

TEST(Dir, MoveReportsAMissingSourceAndRefusesToGoIntoItself)
{
    Tree source;

    rig.run([&]
    {
        makeTree("/s");
        result[0] = mdlwr::fs::dir::move("/missing", "/m");
        result[1] = mdlwr::fs::dir::move("/s", "/s/inside");
        inspect("/s", source);
    });

    CHECK_EQUAL(mdlwr::NO_ENTRY, result[0]);
    CHECK_EQUAL(mdlwr::INVALID_PARAMETER, result[1]);
    checkWholeTree(source);
}
