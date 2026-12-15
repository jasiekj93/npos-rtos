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
#include <libnpos/sys/fs/msg/file/Close.hpp>
#include <libnpos/sys/fs/msg/file/Read.hpp>
#include <libnpos/sys/fs/msg/file/Write.hpp>
#include <libnpos/sys/fs/msg/file/Remove.hpp>
#include <libnpos/sys/fs/msg/dir/Open.hpp>
#include <libnpos/sys/fs/msg/dir/Close.hpp>
#include <libnpos/sys/fs/msg/dir/Read.hpp>
#include <libnpos/sys/fs/msg/dir/Make.hpp>
#include <libnpos/sys/fs/msg/dir/Remove.hpp>
#include <libnpos/sys/fs/msg/Rename.hpp>
#include <libnpos/littlefs/hal/Flash.hpp>
#include <libnpos/littlefs/hal/ICache.hpp>

namespace npos::littlefs
{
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
            // Access the file was opened with (LFS_O_RDONLY, LFS_O_WRONLY or both), littlefs asserts on the rest.
            int access = 0;
        };

        // An open directory. It is free when the owner is NULL_PORT.
        struct Dir
        {
            lfs_dir_t handle;
            kernel::ipc::PortId owner = kernel::ipc::NULL_PORT;
        };

        /**
         * @param mountPath where the filesystem is visible ("/", "/ram"). Must outlive the port.
         * @param files slots of open files, their number is the limit of open files.
         * @param icache optional, disabled while the flash is programmed.
         */
        Port(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt&, hal::Flash&, hal::ICache* icache,
            etl::string_view mountPath, etl::span<File> fileStorage, etl::span<Dir> dirStorage, Priority priority = 0);

        void process() override;

        bool mount();
        inline bool isMounted() const { return mounted; }

        void handle(kernel::ipc::Message& message);

    protected:
        void onFileOpen(sys::fs::msg::file::Open&);
        void onFileClose(sys::fs::msg::file::Close&);
        void onFileRead(sys::fs::msg::file::Read&);
        void onFileWrite(sys::fs::msg::file::Write&);
        void onFileRemove(sys::fs::msg::file::Remove&);
        
        void onDirOpen(sys::fs::msg::dir::Open&);
        void onDirClose(sys::fs::msg::dir::Close&);
        void onDirRead(sys::fs::msg::dir::Read&);
        void onDirMake(sys::fs::msg::dir::Make&);
        void onDirRemove(sys::fs::msg::dir::Remove&);

        // Does not replace an existing entry (littlefs would), and does not move a directory into itself.
        void onRename(sys::fs::msg::Rename&);

        bool checkFileOid(sys::fs::File, kernel::ipc::Message&);
        bool checkDirOid(sys::fs::Dir, kernel::ipc::Message&);

        // Takes the mount path off the path, the rest is null terminated ("/ram/a.txt" -> "/a.txt").
        sys::fs::Status toLocalPath(etl::string_view path, sys::Path& local) const;

        // lfs_remove removes both files and directories, so the type is checked first.
        sys::fs::Status remove(etl::string_view path, uint8_t expectedType);

        int readDisk(lfs_block_t block, lfs_off_t offset, void* buffer, lfs_size_t size);
        int programDisk(lfs_block_t block, lfs_off_t offset, const void* buffer, lfs_size_t size);
        int eraseDisk(lfs_block_t block);
        int syncDisk();

    private:
        hal::Flash& flash;
        hal::ICache* icache;
        etl::string_view mountPath;
        etl::span<File> files;
        etl::span<Dir> dirs;

        lfs_t filesystem{};
        lfs_config config{};
        alignas(4) uint8_t readBuffer[CACHE_SIZE];
        alignas(4) uint8_t programBuffer[CACHE_SIZE];
        alignas(4) uint8_t lookaheadBuffer[LOOKAHEAD_SIZE];
        bool mounted = false;
    };

    template<size_t STACK, size_t MESSAGE_QUEUE, size_t FILES, size_t DIRS>
    class PortStatic : public Port
    {
    public:
        PortStatic(etl::string_view name, hal::Flash& flash, hal::ICache* icache, etl::string_view mountPath,
            Priority priority = 0)
            : Port(name, etl::span<uint32_t>(stackStorage, STACK), queueStorage, flash, icache,
                mountPath, etl::span<File>(fileStorage), etl::span<Dir>(dirStorage), priority)
        {
        }

    private:
        alignas(16) uint32_t stackStorage[STACK];
        kernel::ipc::Port::MessageQueue<MESSAGE_QUEUE> queueStorage;
        etl::array<Port::File, FILES> fileStorage;
        etl::array<Port::Dir, DIRS> dirStorage;
    };
}
