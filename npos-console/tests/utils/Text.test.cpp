/**
 * @file Text.test.cpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <cstring>

#include <libnpos/sys/Path.hpp>
#include <libnpos/console/utils/Text.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos::console::utils;

TEST_GROUP(Text)
{
    etl::string<npos::sys::MAX_PATH_LENGTH> path;

    bool resolve(const char* directory, const char* argument)
    {
        return text::resolve(directory, argument, path);
    }
};

TEST(Text, TrimRemovesSurroundingSpaces)
{
    CHECK_TRUE(text::trim("  a b  ") == "a b");
    CHECK_TRUE(text::trim("   ").empty());
    CHECK_TRUE(text::trim("").empty());
    CHECK_TRUE(text::trim("x") == "x");
}

TEST(Text, TokenCutsFirstWord)
{
    etl::string_view rest = "  one  two three ";

    CHECK_TRUE(text::token(rest) == "one");
    CHECK_TRUE(rest == "two three");
    CHECK_TRUE(text::token(rest) == "two");
    CHECK_TRUE(text::token(rest) == "three");
    CHECK_TRUE(rest.empty());
    CHECK_TRUE(text::token(rest).empty());
}

TEST(Text, ResolveKeepsAbsolutePath)
{
    CHECK_TRUE(resolve("/dir", "/a/b"));
    STRCMP_EQUAL("/a/b", path.c_str());
}

TEST(Text, ResolveJoinsRelativePathWithDirectory)
{
    CHECK_TRUE(resolve("/dir", "a.txt"));
    STRCMP_EQUAL("/dir/a.txt", path.c_str());
}

TEST(Text, ResolveOfEmptyPathIsTheDirectory)
{
    CHECK_TRUE(resolve("/dir/sub", ""));
    STRCMP_EQUAL("/dir/sub", path.c_str());
}

TEST(Text, ResolveOfRootIsRoot)
{
    CHECK_TRUE(resolve("/", ""));
    STRCMP_EQUAL("/", path.c_str());
}

TEST(Text, ResolveHandlesDotAndRepeatedSlashes)
{
    CHECK_TRUE(resolve("/a", ".//b///./c/"));
    STRCMP_EQUAL("/a/b/c", path.c_str());
}

TEST(Text, ResolveHandlesParentDirectory)
{
    CHECK_TRUE(resolve("/a/b", ".."));
    STRCMP_EQUAL("/a", path.c_str());
    CHECK_TRUE(resolve("/a/b", "../c"));
    STRCMP_EQUAL("/a/c", path.c_str());
    CHECK_TRUE(resolve("/a/b", "../../.."));
    STRCMP_EQUAL("/", path.c_str());
}

TEST(Text, ResolveAcceptsPathOfExactlyMaximumLength)
{
    // "/" + 31 + "/" + 30 = 63, plus one more character gives 64
    etl::string<80> argument = "/";
    argument.append(31, 'a');
    argument.append("/");
    argument.append(31, 'b');
    CHECK_EQUAL(64, argument.size());

    CHECK_TRUE(text::resolve("/", argument.c_str(), path));
    CHECK_EQUAL(64, path.size());
}

TEST(Text, ResolveRejectsPathLongerThanMaximum)
{
    etl::string<80> argument = "/";
    argument.append(31, 'a');
    argument.append("/");
    argument.append(32, 'b');
    CHECK_EQUAL(65, argument.size());

    CHECK_FALSE(text::resolve("/", argument.c_str(), path));
}

TEST(Text, ResolveRejectsRelativePathThatOverflowsWithDirectory)
{
    etl::string<80> directory = "/";
    directory.append(40, 'd');

    CHECK_FALSE(text::resolve(directory.c_str(), "0123456789012345678901234", path));
}

TEST(Text, AppendNumberWritesDecimalDigits)
{
    etl::string<16> out;

    text::appendNumber(out, 0);
    text::appendNumber(out, 1205);
    text::appendNumber(out, 4294967295u);

    STRCMP_EQUAL("012054294967295", out.c_str());
}

TEST(Text, AppendNumberPadsToWidth)
{
    etl::string<16> out;

    text::appendNumber(out, 42, 5);

    STRCMP_EQUAL("   42", out.c_str());
}

TEST(Text, AppendNumberDoesNotTruncateWiderNumbers)
{
    etl::string<16> out;

    text::appendNumber(out, 12345, 2);

    STRCMP_EQUAL("12345", out.c_str());
}

TEST(Text, DescribeNamesFilesystemStatuses)
{
    using npos::sys::fs::Status;

    STRCMP_EQUAL("success", text::describe(Status::SUCCESS));
    STRCMP_EQUAL("no such file or directory", text::describe(Status::NO_ENTRY));
    STRCMP_EQUAL("is a directory", text::describe(Status::IS_A_DIRECTORY));
    STRCMP_EQUAL("not a directory", text::describe(Status::NOT_A_DIRECTORY));
    STRCMP_EQUAL("end of directory", text::describe(Status::END_OF_DIRECTORY));
    STRCMP_EQUAL("not empty", text::describe(Status::NOT_EMPTY));
    STRCMP_EQUAL("different filesystems", text::describe(Status::CROSS_FILESYSTEM));
    STRCMP_EQUAL("filesystem not available", text::describe(Status::RECIPIENT_NOT_FOUND));
}

TEST(Text, DescribeCoversEveryFilesystemStatus)
{
    using npos::sys::fs::Status;

    for(int status = Status::SUCCESS; status <= Status::CROSS_FILESYSTEM; status++)
        CHECK_TRUE(std::strcmp("unknown error", text::describe(static_cast<Status>(status))) != 0);
}

TEST(Text, DescribeNamesDeviceStatuses)
{
    using npos::sys::dev::Status;

    STRCMP_EQUAL("success", text::describe(Status::SUCCESS));
    STRCMP_EQUAL("no such device", text::describe(Status::NO_DEVICE));
    STRCMP_EQUAL("device is used by another program", text::describe(Status::LOCKED));
}

TEST(Text, DescribeCoversEveryDeviceStatus)
{
    using npos::sys::dev::Status;

    for(int status = Status::SUCCESS; status <= Status::SYSTEM_ERROR; status++)
        CHECK_TRUE(std::strcmp("unknown error", text::describe(static_cast<Status>(status))) != 0);
}

TEST(Text, DescribeFallsBackForUnknownValues)
{
    STRCMP_EQUAL("unknown error", text::describe(static_cast<npos::sys::fs::Status>(200)));
    STRCMP_EQUAL("unknown error", text::describe(static_cast<npos::sys::dev::Status>(200)));
}

TEST(Text, PortOfASenderWithoutAName)
{
    STRCMP_EQUAL("{7}", text::printPort(7).c_str());
    STRCMP_EQUAL("{255}", text::printPort(255).c_str());
}
