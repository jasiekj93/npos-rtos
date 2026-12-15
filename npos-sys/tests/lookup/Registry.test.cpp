#include <libnpos/sys/lookup/Registry.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos::kernel;
using namespace npos::sys::lookup;

TEST_GROUP(Registry)
{
    Registry::EntryStorage<4> storage;
    Registry registry{storage};

    static ipc::Oid oid(ipc::PortId port, ipc::ObjectId object = ipc::NULL_OBJECT)
    {
        return ipc::Oid{port, object};
    }

    static size_t consumed(const Registry::Entry* entry)
    {
        return Registry::getConsumedLength(*entry);
    }
};

TEST(Registry, AddsDevicesAndPaths)
{
    CHECK_EQUAL(msg::SUCCESS, registry.add(msg::Kind::DEVICE, "uart0", oid(3)));
    CHECK_EQUAL(msg::SUCCESS, registry.add(msg::Kind::PATH, "/", oid(4)));
    CHECK_EQUAL(2, registry.size());
}

TEST(Registry, DeviceAndPathMayHaveTheSameName)
{
    CHECK_EQUAL(msg::SUCCESS, registry.add(msg::Kind::DEVICE, "/ram", oid(3)));
    CHECK_EQUAL(msg::SUCCESS, registry.add(msg::Kind::PATH, "/ram", oid(4)));
}

TEST(Registry, RejectsDuplicates)
{
    registry.add(msg::Kind::DEVICE, "uart0", oid(3));
    registry.add(msg::Kind::PATH, "/ram", oid(4));

    CHECK_EQUAL(msg::ALREADY_EXISTS, registry.add(msg::Kind::DEVICE, "uart0", oid(5)));
    CHECK_EQUAL(msg::ALREADY_EXISTS, registry.add(msg::Kind::PATH, "/ram", oid(5)));
    CHECK_EQUAL(2, registry.size());
}

TEST(Registry, RejectsInvalidNames)
{
    CHECK_EQUAL(msg::INVALID_NAME, registry.add(msg::Kind::DEVICE, "", oid(3)));
    CHECK_EQUAL(msg::INVALID_NAME, registry.add(msg::Kind::PATH, "", oid(3)));
    CHECK_EQUAL(msg::INVALID_NAME, registry.add(msg::Kind::PATH, "ram", oid(3)));
    CHECK_EQUAL(msg::INVALID_NAME, registry.add(msg::Kind::PATH, "/ram/", oid(3)));
    etl::string<npos::sys::MAX_PATH_LENGTH + 1> tooLong(npos::sys::MAX_PATH_LENGTH + 1, 'a');
    CHECK_EQUAL(msg::INVALID_NAME, registry.add(msg::Kind::DEVICE, tooLong, oid(3)));
    CHECK_EQUAL(0, registry.size());
}

TEST(Registry, AcceptsTheLongestName)
{
    etl::string<npos::sys::MAX_PATH_LENGTH> longest(npos::sys::MAX_PATH_LENGTH, 'a');
    CHECK_EQUAL(msg::SUCCESS, registry.add(msg::Kind::DEVICE, longest, oid(3)));
}

TEST(Registry, ReportsAFullRegistry)
{
    for(char c = 'a'; c < 'e'; ++c)
        CHECK_EQUAL(msg::SUCCESS, registry.add(msg::Kind::DEVICE, etl::string_view(&c, 1), oid(3)));

    CHECK_EQUAL(msg::NO_MEMORY, registry.add(msg::Kind::DEVICE, "e", oid(3)));
}

TEST(Registry, CopiesTheName)
{
    {
        char name[] = "uart0";
        registry.add(msg::Kind::DEVICE, name, oid(3));
        name[0] = 'X';
    }

    CHECK(registry.findDevice("uart0") != nullptr);
    CHECK(registry.findDevice("Xart0") == nullptr);
}

TEST(Registry, FindsADeviceByTheExactName)
{
    registry.add(msg::Kind::DEVICE, "uart0", oid(3, 0));
    registry.add(msg::Kind::DEVICE, "uart1", oid(3, 1));

    auto* entry = registry.findDevice("uart1");

    CHECK(entry != nullptr);
    CHECK(oid(3, 1) == entry->oid);
    CHECK(registry.findDevice("uart") == nullptr);
    CHECK(registry.findDevice("uart10") == nullptr);
}

TEST(Registry, DoesNotFindAPathAsADevice)
{
    registry.add(msg::Kind::PATH, "/ram", oid(4));

    CHECK(registry.findDevice("/ram") == nullptr);
}

TEST(Registry, FindsTheLongestMountPath)
{
    registry.add(msg::Kind::PATH, "/", oid(1));
    registry.add(msg::Kind::PATH, "/ram", oid(2));
    registry.add(msg::Kind::PATH, "/ram/fast", oid(3));

    CHECK(oid(1) == registry.findPath("/etc/config")->oid);
    CHECK(oid(2) == registry.findPath("/ram/file.txt")->oid);
    CHECK(oid(3) == registry.findPath("/ram/fast/file.txt")->oid);
    CHECK(oid(2) == registry.findPath("/ram/slow/file.txt")->oid);
}

TEST(Registry, MountPathCoversItselfAndItsDirectoriesOnly)
{
    registry.add(msg::Kind::PATH, "/", oid(1));
    registry.add(msg::Kind::PATH, "/ram", oid(2));

    CHECK(oid(2) == registry.findPath("/ram")->oid);
    CHECK(oid(1) == registry.findPath("/ramdisk/file")->oid);
    CHECK(oid(1) == registry.findPath("/ra")->oid);
}

TEST(Registry, ConsumedLengthIsTheLengthOfTheMountPathAndZeroForTheRoot)
{
    registry.add(msg::Kind::PATH, "/", oid(1));
    registry.add(msg::Kind::PATH, "/ram", oid(2));

    CHECK_EQUAL(0, consumed(registry.findPath("/etc/config")));
    CHECK_EQUAL(4, consumed(registry.findPath("/ram/file.txt")));
    CHECK_EQUAL(4, consumed(registry.findPath("/ram")));
}

TEST(Registry, FindsNoPathWhenNoneCoversIt)
{
    registry.add(msg::Kind::PATH, "/ram", oid(2));

    CHECK(registry.findPath("/etc") == nullptr);
    CHECK(registry.findPath("relative/path") == nullptr);
    CHECK(registry.findPath("") == nullptr);
}

TEST(Registry, RootDoesNotCoverARelativePath)
{
    registry.add(msg::Kind::PATH, "/", oid(1));

    CHECK(registry.findPath("file.txt") == nullptr);
    CHECK(registry.findPath("") == nullptr);
    CHECK(registry.findPath("/") != nullptr);
}

TEST(Registry, FindsAPortByTheNameItRegistered)
{
    registry.add(msg::Kind::DEVICE, "uart0", oid(3, 0));

    auto* entry = registry.findName(3);

    CHECK(entry != nullptr);
    STRCMP_EQUAL("uart0", entry->name.c_str());
}

TEST(Registry, PrefersADeviceNameToAMountPath)
{
    registry.add(msg::Kind::PATH, "/ram", oid(3));
    registry.add(msg::Kind::DEVICE, "flash0", oid(3, 1));

    auto* entry = registry.findName(3);

    CHECK(entry != nullptr);
    STRCMP_EQUAL("flash0", entry->name.c_str());
}

TEST(Registry, GivesTheFirstNameOfAPortThatRegisteredMany)
{
    registry.add(msg::Kind::DEVICE, "uart0", oid(3, 0));
    registry.add(msg::Kind::DEVICE, "uart1", oid(3, 1));

    STRCMP_EQUAL("uart0", registry.findName(3)->name.c_str());
}

TEST(Registry, FindsNoNameOfAPortThatRegisteredNothing)
{
    registry.add(msg::Kind::DEVICE, "uart0", oid(3, 0));

    CHECK(registry.findName(4) == nullptr);
}
