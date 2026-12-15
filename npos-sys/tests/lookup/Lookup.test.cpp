#include <libnpos/sys/lookup/Lookup.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos::kernel;
using namespace npos::sys::lookup;

// The port is not run by a scheduler here, only handle() is called with messages made by hand.
TEST_GROUP(LookupHandle)
{
    LookupStatic<256, 4, 4> lookup;

    msg::Status registerFrom(ipc::PortId sender, msg::Kind kind, etl::string_view name,
        ipc::ObjectId object = ipc::NULL_OBJECT)
    {
        msg::Register request(kind, name, object);
        request.sender = sender;
        lookup.handle(request);
        return request.getStatus();
    }
};

TEST(LookupHandle, RegistersThePortOfTheSender)
{
    CHECK_EQUAL(msg::SUCCESS, registerFrom(7, msg::Kind::DEVICE, "uart0", 2));

    msg::Find request(msg::Kind::DEVICE, "uart0");
    lookup.handle(request);

    CHECK_EQUAL(msg::SUCCESS, request.getStatus());
    CHECK((ipc::Oid{7, 2} == request.getFound()));
    CHECK_EQUAL(5, request.getConsumedLength());
}

TEST(LookupHandle, IgnoresThePortWrittenInTheMessage)
{
    msg::Register request(msg::Kind::DEVICE, "uart0", 1);
    request.sender = 7;
    request.input.link.target.port = 99;
    lookup.handle(request);

    msg::Find find(msg::Kind::DEVICE, "uart0");
    lookup.handle(find);

    CHECK_EQUAL(7, find.getFound().port);
}

TEST(LookupHandle, ReportsRegistrationErrors)
{
    registerFrom(7, msg::Kind::PATH, "/");

    CHECK_EQUAL(msg::ALREADY_EXISTS, registerFrom(8, msg::Kind::PATH, "/"));
    CHECK_EQUAL(msg::INVALID_NAME, registerFrom(8, msg::Kind::PATH, "ram"));
}

TEST(LookupHandle, ReportsANameThatIsNotRegistered)
{
    msg::Find device(msg::Kind::DEVICE, "uart0");
    lookup.handle(device);

    msg::Find path(msg::Kind::PATH, "/ram/file");
    lookup.handle(path);

    CHECK_EQUAL(msg::NOT_FOUND, device.getStatus());
    CHECK_EQUAL(msg::NOT_FOUND, path.getStatus());
}

TEST(LookupHandle, FindsTheFilesystemWithTheLongestPathAndTellsWhereTheRestStarts)
{
    registerFrom(1, msg::Kind::PATH, "/");
    registerFrom(2, msg::Kind::PATH, "/ram");

    msg::Find inRam(msg::Kind::PATH, "/ram/file.txt");
    lookup.handle(inRam);
    msg::Find inRoot(msg::Kind::PATH, "/etc/file.txt");
    lookup.handle(inRoot);

    CHECK_EQUAL(2, inRam.getFound().port);
    CHECK_EQUAL(4, inRam.getConsumedLength());
    CHECK_EQUAL(1, inRoot.getFound().port);
    CHECK_EQUAL(0, inRoot.getConsumedLength());
}

TEST(LookupHandle, ReportsAFullRegistry)
{
    registerFrom(1, msg::Kind::DEVICE, "a");
    registerFrom(1, msg::Kind::DEVICE, "b");
    registerFrom(1, msg::Kind::DEVICE, "c");
    registerFrom(1, msg::Kind::DEVICE, "d");

    CHECK_EQUAL(msg::NO_MEMORY, registerFrom(1, msg::Kind::DEVICE, "e"));
}

TEST(LookupHandle, AnswersAnUnknownRequest)
{
    ipc::Message request{};
    request.type = 0x7FFF;
    lookup.handle(request);

    CHECK_EQUAL(msg::UNKNOWN_REQUEST, request.output.status);
}

TEST(LookupHandle, FindsTheNameOfAPort)
{
    registerFrom(7, msg::Kind::DEVICE, "uart0", 2);
    char buffer[32];

    msg::FindName request(7, etl::span<char>(buffer, sizeof(buffer)));
    lookup.handle(request);

    CHECK_EQUAL(msg::SUCCESS, request.getStatus());
    CHECK(request.getName() == "uart0");
}

TEST(LookupHandle, ReportsAPortWithoutAName)
{
    registerFrom(7, msg::Kind::DEVICE, "uart0", 2);
    char buffer[32];

    msg::FindName request(8, etl::span<char>(buffer, sizeof(buffer)));
    lookup.handle(request);

    CHECK_EQUAL(msg::NOT_FOUND, request.getStatus());
}

TEST(LookupHandle, DoesNotOverflowABufferThatIsTooSmallForTheName)
{
    registerFrom(7, msg::Kind::DEVICE, "uart0", 2);
    char buffer[4] = {'#', '#', '#', '#'};

    msg::FindName request(7, etl::span<char>(buffer, sizeof(buffer)));
    lookup.handle(request);

    CHECK_EQUAL(msg::NO_MEMORY, request.getStatus());
    MEMCMP_EQUAL("####", buffer, 4);
}

TEST(LookupHandle, IsNamedLookup)
{
    STRCMP_EQUAL("lookup", lookup.getName().data());
}
