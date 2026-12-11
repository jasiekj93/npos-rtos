#pragma once

/**
 * @file Port.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <cstdint>

#include <etl/array.h>
#include <etl/span.h>
#include <etl/string_view.h>

#include <liblittlefs/lfs.h>

#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/sys/Path.hpp>
#include <libnpos/sys/fs/Status.hpp>
#include <libnpos/sys/fs/msg/file/Open.hpp>
#include <libnpos/littlefs/hal/Flash.hpp>
#include <libnpos/littlefs/hal/ICache.hpp>

namespace npos::littlefs
{
    /**
     * @brief Port of a littlefs filesystem on a flash device. It mounts (or formats) the flash, registers
     * itself in the Lookup under the mount path and answers the filesystem requests. Give it a lower priority
     * than the Lookup. All the memory is given by the constructor, nothing is allocated.
     *
     * Only the requests that have a message in npos-sys are handled (file open); the others are answered
     * with MESSAGE_NOT_SUPPORTED.
     */
    class Port : public kernel::ipc::Port
    {
    public:
        static constexpr size_t CACHE_SIZE = 256;
        static constexpr size_t LOOKAHEAD_SIZE = 256;

        // An open file. It is free when the owner is NULL_PORT.
        struct File
        {
            lfs_file_t handle;
            lfs_file_config config;
            alignas(4) uint8_t buffer[CACHE_SIZE];
            kernel::ipc::PortId owner = kernel::ipc::NULL_PORT;
        };

        /**
         * @param mountPath where the filesystem is visible ("/", "/ram"). Must outlive the port.
         * @param files slots of open files, their number is the limit of open files.
         * @param icache optional, disabled while the flash is programmed.
         */
        Port(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt&, hal::Flash&, hal::ICache* icache,
            etl::string_view mountPath, etl::span<File> files, Priority priority = 0);

        void process() override;

        // Mounts the flash, formats it when it holds no filesystem. process() does it first, it is public
        // so the requests can be handled without a scheduler.
        bool mount();
        inline bool isMounted() const { return mounted; }

        // Fills the output of one request. process() uses it.
        void handle(kernel::ipc::Message& message);

    private:
        void onFileOpen(sys::fs::msg::file::Open&);

        // Takes the mount path off the path, the rest is null terminated ("/ram/a.txt" -> "/a.txt").
        sys::fs::Status toLocalPath(etl::string_view path, sys::Path& local) const;

        int readDisk(lfs_block_t block, lfs_off_t offset, void* buffer, lfs_size_t size);
        int programDisk(lfs_block_t block, lfs_off_t offset, const void* buffer, lfs_size_t size);
        int eraseDisk(lfs_block_t block);
        int syncDisk();

        hal::Flash& flash;
        hal::ICache* icache;
        etl::string_view mountPath;
        etl::span<File> files;

        lfs_t filesystem{};
        lfs_config config{};
        alignas(4) uint8_t readBuffer[CACHE_SIZE];
        alignas(4) uint8_t programBuffer[CACHE_SIZE];
        alignas(4) uint8_t lookaheadBuffer[LOOKAHEAD_SIZE];
        bool mounted = false;
    };

    namespace detail
    {
        // The storage is the first base of PortStatic, so it exists before the Port gets references to it.
        template<size_t STACK, size_t MESSAGE_QUEUE, size_t FILES>
        struct PortStorage
        {
            alignas(16) uint32_t stackStorage[STACK];
            kernel::ipc::Port::MessageQueue<MESSAGE_QUEUE> queueStorage;
            etl::array<Port::File, FILES> fileStorage;
        };
    }

    template<size_t STACK, size_t MESSAGE_QUEUE, size_t FILES>
    class PortStatic : private detail::PortStorage<STACK, MESSAGE_QUEUE, FILES>, public Port
    {
    public:
        PortStatic(etl::string_view name, hal::Flash& flash, hal::ICache* icache, etl::string_view mountPath,
            Priority priority = 0)
            : Port(name, etl::span<uint32_t>(this->stackStorage, STACK), this->queueStorage, flash, icache,
                mountPath, etl::span<File>(this->fileStorage), priority)
        {
        }
    };
}
