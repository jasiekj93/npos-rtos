#pragma once

/**
 * @file Rig.hpp
 * @author Adrian Szczepanski
 * @date 15-12-2026
 */

#include <type_traits>

#include <etl/span.h>
#include <etl/string.h>

#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/sys/fs/Api.hpp>
#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/sys/lookup/Lookup.hpp>
#include <libnpos/littlefs/Port.hpp>
#include <libnpos/driver/Port.hpp>
#include <libnpos/driver/handler/HashProcessor.hpp>

#include "FakeHash.hpp"
#include "RamFlash.hpp"

namespace mock
{
    class FakeTickSource : public npos::kernel::TickSource
    {
    public:
        npos::kernel::Tick getTick() override { return current++; }

    private:
        npos::kernel::Tick current = 0;
    };

    /**
     * @brief Runs a function in the fiber of a port, with a Lookup, two littlefs ports on RAM flashes (the root "/" and
     * "/ram", so a path can go from one filesystem to the other) and the hash driver "/dev/hash" with a FakeHash.
     * The function can't use CHECKs (they would jump over the stack of the fiber): it writes what it learned to
     * variables, and the test looks at them after run().
     */
    class Rig
    {
    public:
        static constexpr size_t MAX_CONTENT = 1100;

        Rig()
        {
            npos::sys::lookup::api::lookupPort = npos::kernel::ipc::NULL_PORT;
            drivers.add(processor);
        }

        template<typename Body>
        void run(Body&& body)
        {
            using Callable = std::remove_reference_t<Body>;

            Runner runner(&Rig::invoke<Callable>, &body);
            Watchdog watchdog;

            // Ports: lookup 0, root 1, ram 2, drivers 3, runner 4, watchdog 5.
            npos::kernel::ipc::SystemBusStatic<6> bus;
            bus.add(lookup);
            bus.add(root);
            bus.add(ram);
            bus.add(drivers);
            bus.add(runner);
            bus.add(watchdog);
            bus.makeActive();

            npos::kernel::nps::SchedulerStatic<6> scheduler(tickSource);
            scheduler.add(lookup);
            scheduler.add(root);
            scheduler.add(ram);
            scheduler.add(drivers);
            scheduler.add(runner);
            scheduler.add(watchdog);
            scheduler.run();

            finished = runner.finished;
        }

        // The helpers below are for the functions given to run(). They use the api of the system, not the middleware
        // that is tested.

        // Makes (or replaces) a file with the text.
        static npos::sys::fs::Status make(etl::string_view path, etl::string_view text)
        {
            npos::sys::fs::File file;
            auto status = npos::sys::fs::file::open(file, path,
                npos::sys::fs::Flag::WRITE_ONLY | npos::sys::fs::Flag::CREATE | npos::sys::fs::Flag::TRUNCATE);

            if(status != npos::sys::fs::Status::SUCCESS)
                return status;

            status = npos::sys::fs::file::write(file, etl::span<const uint8_t>(
                reinterpret_cast<const uint8_t*>(text.data()), text.size()));

            auto closeStatus = npos::sys::fs::file::close(file);
            return (status != npos::sys::fs::Status::SUCCESS) ? status : closeStatus;
        }

        // Makes a file of `size` bytes with the bytes of byteAt().
        static npos::sys::fs::Status makePattern(etl::string_view path, size_t size)
        {
            npos::sys::fs::File file;
            auto status = npos::sys::fs::file::open(file, path,
                npos::sys::fs::Flag::WRITE_ONLY | npos::sys::fs::Flag::CREATE | npos::sys::fs::Flag::TRUNCATE);

            if(status != npos::sys::fs::Status::SUCCESS)
                return status;

            uint8_t buffer[64];

            for(size_t done = 0; done < size and status == npos::sys::fs::Status::SUCCESS; done += sizeof(buffer))
            {
                auto chunk = (size - done < sizeof(buffer)) ? size - done : sizeof(buffer);

                for(size_t i = 0; i < chunk; i++)
                    buffer[i] = byteAt(done + i);

                status = npos::sys::fs::file::write(file, etl::span<const uint8_t>(buffer, chunk));
            }

            auto closeStatus = npos::sys::fs::file::close(file);
            return (status != npos::sys::fs::Status::SUCCESS) ? status : closeStatus;
        }

        static uint8_t byteAt(size_t index)
        {
            return static_cast<uint8_t>(index * 7 + 3);
        }

        // The content of a file (up to 64 bytes), "<missing>" when it can't be opened.
        static etl::string<64> read(etl::string_view path)
        {
            npos::sys::fs::File file;
            uint8_t buffer[64] = {};
            size_t bytesRead = 0;

            if(npos::sys::fs::file::open(file, path, npos::sys::fs::Flag::READ_ONLY) != npos::sys::fs::Status::SUCCESS)
                return etl::string<64>("<missing>");

            npos::sys::fs::file::read(file, buffer, sizeof(buffer), bytesRead);
            npos::sys::fs::file::close(file);
            return etl::string<64>(reinterpret_cast<const char*>(buffer), bytesRead);
        }

        // Reads the whole file to the buffer (all of it, unlike read()). The size of the file, or -1 when it can't be opened
        // or does not fit.
        static long readInto(etl::string_view path, etl::span<uint8_t> buffer)
        {
            npos::sys::fs::File file;
            size_t size = 0;

            if(npos::sys::fs::file::open(file, path, npos::sys::fs::Flag::READ_ONLY, &size) != npos::sys::fs::Status::SUCCESS)
                return -1;

            size_t done = 0;

            while(done < size and done < buffer.size())
            {
                size_t bytesRead = 0;

                if(npos::sys::fs::file::read(file, etl::span<uint8_t>(buffer.data() + done, buffer.size() - done),
                    buffer.size() - done, bytesRead) != npos::sys::fs::Status::SUCCESS or bytesRead == 0)
                {
                    break;
                }

                done += bytesRead;
            }

            npos::sys::fs::file::close(file);
            return (done == size) ? static_cast<long>(size) : -1;
        }

        // The size of a file, or -1 when it can't be opened.
        static long sizeOf(etl::string_view path)
        {
            npos::sys::fs::File file;
            size_t size = 0;

            if(npos::sys::fs::file::open(file, path, npos::sys::fs::Flag::READ_ONLY, &size) != npos::sys::fs::Status::SUCCESS)
                return -1;

            npos::sys::fs::file::close(file);
            return static_cast<long>(size);
        }

        // A directory can be opened, a file gives NOT_A_DIRECTORY, a missing path NO_ENTRY.
        static npos::sys::fs::Status kindOf(etl::string_view path)
        {
            npos::sys::fs::Dir dir;
            auto status = npos::sys::fs::dir::open(dir, path);

            if(status == npos::sys::fs::Status::SUCCESS)
                npos::sys::fs::dir::close(dir);

            return status;
        }

        // The run() ended because the function ended, not because the watchdog stopped a hang.
        bool finished = false;

        RamFlash rootFlash;
        RamFlash ramFlash;
        FakeHash fakeHash;

    private:
        template<typename Callable>
        static void invoke(void* context)
        {
            (*static_cast<Callable*>(context))();
        }

        class Runner : public npos::kernel::ipc::PortStatic<8192, 2>
        {
        public:
            Runner(void (*body)(void*), void* context)
                : PortStatic("runner", 1), body(body), context(context)
            {
            }

            void process() override
            {
                body(context);
                finished = true;
                npos::kernel::nps::Scheduler::stop();
            }

            bool finished = false;

        private:
            void (*body)(void*);
            void* context;
        };

        // Ends a test that would hang, nothing can starve it.
        class Watchdog : public npos::kernel::ipc::PortStatic<512, 2>
        {
        public:
            Watchdog() : PortStatic("watchdog", 30) {}

            void process() override
            {
                npos::kernel::nps::Scheduler::sleep(50000);
                npos::kernel::nps::Scheduler::stop();
            }
        };

        FakeTickSource tickSource;
        npos::sys::lookup::LookupStatic<1024, 8, 8> lookup{10};
        npos::littlefs::PortStatic<4096, 4, 2, 2> root{"root", rootFlash, nullptr, "/", 5};
        npos::littlefs::PortStatic<4096, 4, 2, 2> ram{"ram", ramFlash, nullptr, "/ram", 5};
        npos::driver::PortStatic<2048, 4, 2> drivers{"drivers", 5};
        npos::driver::handler::HashProcessor processor{"/dev/hash", fakeHash};
    };
}
