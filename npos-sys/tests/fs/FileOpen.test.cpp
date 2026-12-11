// #include <libnpos/sys/fs/Api.hpp>
// #include <libnpos/sys/fs/msg/file/Open.hpp>
// #include <libnpos/sys/lookup/Api.hpp>
// #include <libnpos/sys/lookup/Lookup.hpp>
// #include <libnpos/kernel/ipc/SystemBus.hpp>
// #include <libnpos/kernel/nps/Scheduler.hpp>

// #include <CppUTest/TestHarness.h>

// using namespace npos::kernel;
// using namespace npos::sys;

// namespace
// {
//     class FakeTickSource : public TickSource
//     {
//     public:
//         Tick getTick() override { return current++; }

//     private:
//         Tick current = 0;
//     };

//     using BasePort = ipc::PortStatic<1024, 2>;

//     // Two filesystems get the requests and note what they got. The fibers can't use CHECKs, so the test
//     // looks at the notes after run().
//     struct Notes
//     {
//         size_t requests = 0;
//         etl::string<32> lastPath;
//         fs::Flags lastFlags = fs::READ_ONLY;
//     };

//     struct Results
//     {
//         Notes root;
//         Notes ram;

//         etl::optional<ipc::Oid> etc;
//         etl::optional<ipc::Oid> ramFile;
//         etl::optional<ipc::Oid> ramRoot;
//         etl::optional<ipc::Oid> missing;
//         etl::optional<ipc::Oid> relative;
//         etl::optional<ipc::Oid> noFilesystem;

//         fs::Status etcStatus = fs::IO_ERROR;
//         fs::Status missingStatus = fs::SUCCESS;
//     };

//     Results results;

//     class Filesystem : public BasePort
//     {
//     public:
//         Filesystem(const char* name, const char* mountPath, Notes& notes, ipc::ObjectId file, Priority priority)
//             : BasePort(name, priority), mountPath(mountPath), notes(notes), file(file)
//         {
//         }

//         void process() override
//         {
//             lookup::api::registerPath(mountPath);

//             for(;;)
//             {
//                 ipc::Message* message = nullptr;
//                 receive(&message);
//                 auto& request = *static_cast<fs::msg::file::Open*>(message);

//                 ++notes.requests;
//                 notes.lastPath.assign(request.getPath().begin(), request.getPath().end());
//                 notes.lastFlags = request.getFlags();

//                 if(request.getPath() == "/ram/missing")
//                     request.setStatus(fs::NO_ENTRY);
//                 else
//                     request.setFile({getId(), file}).setStatus(fs::SUCCESS);

//                 respond(message);
//             }
//         }

//     private:
//         const char* mountPath;
//         Notes& notes;
//         ipc::ObjectId file;
//     };

//     class Client : public BasePort
//     {
//     public:
//         using BasePort::BasePort;

//         void process() override
//         {
//             fs::Status status = fs::SUCCESS;

//             results.etc = fs::file::open("/etc/a.txt", fs::READ_ONLY, results.etcStatus);
//             results.ramFile = fs::file::open("/ram/b.txt", static_cast<fs::Flags>(fs::READ_WRITE | fs::CREATE), status);
//             results.ramRoot = fs::file::open("/ram", fs::READ_ONLY, status);
//             results.missing = fs::file::open("/ram/missing", fs::READ_ONLY, results.missingStatus);
//             results.relative = fs::file::open("relative.txt", fs::READ_ONLY, status);

//             nps::Scheduler::stop();
//         }
//     };

//     class NoFilesystemClient : public BasePort
//     {
//     public:
//         using BasePort::BasePort;

//         void process() override
//         {
//             fs::Status status = fs::SUCCESS;
//             results.noFilesystem = fs::file::open("/etc/a.txt", fs::READ_ONLY, status);
//             nps::Scheduler::stop();
//         }
//     };

//     void notAPort(void*)
//     {
//         fs::Status status = fs::SUCCESS;
//         results.noFilesystem = fs::file::open("/etc/a.txt", fs::READ_ONLY, status);
//         nps::Scheduler::stop();
//     }
// }

// TEST_GROUP(FileOpen)
// {
//     FakeTickSource tickSource;

//     void setup() override
//     {
//         lookup::api::lookupPort = ipc::NULL_PORT;
//         results = Results{};
//     }
// };

// // Port ids: lookup 0, root filesystem 1, ram filesystem 2, client 3. The client has the lowest priority,
// // so the filesystems are mounted when it asks.
// TEST(FileOpen, SendsTheRequestToTheFilesystemWithTheLongestMountPath)
// {
//     lookup::LookupStatic<512, 4, 4> lookup(5);
//     Filesystem root("root", "/", results.root, 11, 4);
//     Filesystem ram("ram", "/ram", results.ram, 22, 4);
//     Client client("client", 1);

//     ipc::SystemBusStatic<4> bus;
//     bus.add(lookup);
//     bus.add(root);
//     bus.add(ram);
//     bus.add(client);
//     bus.makeActive();

//     nps::SchedulerStatic<4> scheduler(tickSource);
//     scheduler.add(lookup);
//     scheduler.add(root);
//     scheduler.add(ram);
//     scheduler.add(client);
//     scheduler.run();

//     CHECK(results.etc.has_value());
//     CHECK((ipc::Oid{1, 11} == results.etc.value()));
//     CHECK_EQUAL(fs::SUCCESS, results.etcStatus);

//     CHECK(results.ramFile.has_value());
//     CHECK((ipc::Oid{2, 22} == results.ramFile.value()));
// }

// TEST(FileOpen, TheFilesystemGetsTheWholePathAndTheFlags)
// {
//     lookup::LookupStatic<512, 4, 4> lookup(5);
//     Filesystem root("root", "/", results.root, 11, 4);
//     Filesystem ram("ram", "/ram", results.ram, 22, 4);
//     Client client("client", 1);

//     ipc::SystemBusStatic<4> bus;
//     bus.add(lookup);
//     bus.add(root);
//     bus.add(ram);
//     bus.add(client);
//     bus.makeActive();

//     nps::SchedulerStatic<4> scheduler(tickSource);
//     scheduler.add(lookup);
//     scheduler.add(root);
//     scheduler.add(ram);
//     scheduler.add(client);
//     scheduler.run();

//     // The last requests of the filesystems are the ones noted: "/etc/a.txt" in root, "/ram/missing" in ram.
//     CHECK_EQUAL(1, results.root.requests);
//     STRCMP_EQUAL("/etc/a.txt", results.root.lastPath.c_str());
//     CHECK_EQUAL(fs::READ_ONLY, results.root.lastFlags);

//     CHECK_EQUAL(3, results.ram.requests);
//     STRCMP_EQUAL("/ram/missing", results.ram.lastPath.c_str());
// }

// TEST(FileOpen, OpeningAMountPathItselfIsSentToItsFilesystem)
// {
//     lookup::LookupStatic<512, 4, 4> lookup(5);
//     Filesystem root("root", "/", results.root, 11, 4);
//     Filesystem ram("ram", "/ram", results.ram, 22, 4);
//     Client client("client", 1);

//     ipc::SystemBusStatic<4> bus;
//     bus.add(lookup);
//     bus.add(root);
//     bus.add(ram);
//     bus.add(client);
//     bus.makeActive();

//     nps::SchedulerStatic<4> scheduler(tickSource);
//     scheduler.add(lookup);
//     scheduler.add(root);
//     scheduler.add(ram);
//     scheduler.add(client);
//     scheduler.run();

//     CHECK(results.ramRoot.has_value());
//     CHECK_EQUAL(2, results.ramRoot.value().port);
// }

// TEST(FileOpen, ReturnsNothingWhenTheFilesystemRefuses)
// {
//     lookup::LookupStatic<512, 4, 4> lookup(5);
//     Filesystem root("root", "/", results.root, 11, 4);
//     Filesystem ram("ram", "/ram", results.ram, 22, 4);
//     Client client("client", 1);

//     ipc::SystemBusStatic<4> bus;
//     bus.add(lookup);
//     bus.add(root);
//     bus.add(ram);
//     bus.add(client);
//     bus.makeActive();

//     nps::SchedulerStatic<4> scheduler(tickSource);
//     scheduler.add(lookup);
//     scheduler.add(root);
//     scheduler.add(ram);
//     scheduler.add(client);
//     scheduler.run();

//     CHECK(not results.missing.has_value());
//     CHECK_EQUAL(fs::NO_ENTRY, results.missingStatus);
// }

// TEST(FileOpen, ReturnsNothingWithoutSendingWhenNoFilesystemCoversThePath)
// {
//     lookup::LookupStatic<512, 4, 4> lookup(5);
//     Filesystem root("root", "/", results.root, 11, 4);
//     Filesystem ram("ram", "/ram", results.ram, 22, 4);
//     Client client("client", 1);

//     ipc::SystemBusStatic<4> bus;
//     bus.add(lookup);
//     bus.add(root);
//     bus.add(ram);
//     bus.add(client);
//     bus.makeActive();

//     nps::SchedulerStatic<4> scheduler(tickSource);
//     scheduler.add(lookup);
//     scheduler.add(root);
//     scheduler.add(ram);
//     scheduler.add(client);
//     scheduler.run();

//     // "relative.txt" is covered by no path. The filesystems saw only the four requests with absolute paths.
//     CHECK(not results.relative.has_value());
//     CHECK_EQUAL(4, results.root.requests + results.ram.requests);
// }

// TEST(FileOpen, ReturnsNothingWhenTheLookupDoesNotRun)
// {
//     NoFilesystemClient client("client", 1);

//     ipc::SystemBusStatic<1> bus;
//     bus.add(client);
//     bus.makeActive();

//     nps::SchedulerStatic<1> scheduler(tickSource);
//     scheduler.add(client);
//     scheduler.run();

//     CHECK(not results.noFilesystem.has_value());
// }

// TEST(FileOpen, ReturnsNothingWhenTheCallerIsNotAPort)
// {
//     ipc::SystemBusStatic<1> bus;
//     bus.makeActive();

//     nps::FiberStatic<1024> fiber("plain", notAPort, nullptr, 1);

//     nps::SchedulerStatic<1> scheduler(tickSource);
//     scheduler.add(fiber);
//     scheduler.run();

//     CHECK(not results.noFilesystem.has_value());
// }
