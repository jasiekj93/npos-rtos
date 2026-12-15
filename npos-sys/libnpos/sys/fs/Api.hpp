#pragma once

/**
 * @file Api.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/string.h>
#include <etl/optional.h>
#include <etl/span.h>

#include <libnpos/kernel/ipc/Oid.hpp>
#include <libnpos/sys/fs/Flags.hpp>
#include <libnpos/sys/fs/Status.hpp>
#include <libnpos/sys/fs/Info.hpp>

namespace npos::sys::fs
{
    using File = kernel::ipc::Oid;
    using Dir = kernel::ipc::Oid;

    namespace file
    {
        /**
         * @brief Open a file with the specified path and flags.
         * 
         * @param file The file object to open.
         * @param path The path of the file to open.
         * @param flags The flags for opening the file.
         * @param size Optional pointer to store the size of the file.
         * @return Status The status of the operation.
         */
        Status open(File&, etl::string_view path, Flags, size_t* size = nullptr);
        /**
         * @brief Close the specified file.
         * 
         * @param file The file object to close.
         * @return Status The status of the operation.
         */
        Status close(File&);
        /**
         * @brief Remove the specified file.
         * 
         * @param path The path of the file to remove.
         * @return Status The status of the operation.
         */
        Status remove(etl::string_view path);

        /**
         * @brief Read data from the specified file.
         * 
         * @param file The file object to read from.
         * @param buffer The buffer to store the read data.
         * @param maxLength The maximum number of bytes to read.
         * @param bytesRead The actual number of bytes read.
         * @return Status The status of the operation.
         */
        Status read(File&, etl::span<uint8_t> buffer, size_t maxLength, size_t& bytesRead);

        /**
         * @brief Write data to the specified file.
         * 
         * @param file The file object to write to.
         * @param buffer The data to write.
         * @return Status The status of the operation.
         */
        Status write(File&, etl::span<const uint8_t> buffer);
    }

    namespace dir
    {
        /**
         * @brief Open a directory with the specified path.
         * 
         * @param dir The directory object to open.
         * @param path The path of the directory to open.
         * @return Status The status of the operation.
         */
        Status open(Dir&, etl::string_view path);
        /**
         * @brief Close the specified directory.
         * 
         * @param dir The directory object to close.
         * @return Status The status of the operation.
         */
        Status close(Dir&);

        /**
         * @brief Read an entry from the specified directory.
         * 
         * @param dir The directory object to read from.
         * @param entry The object to store the read entry information.
         * @return Status The status of the operation.
         */
        Status read(Dir&, Info& entry);
        /**
         * @brief Create a directory at the specified path.
         * 
         * @param path The path of the directory to create.
         * @return Status The status of the operation.
         */
        Status make(etl::string_view path);
        /**
         * @brief Remove the directory at the specified path.
         * 
         * @param path The path of the directory to remove.
         * @return Status The status of the operation.
         */
        Status remove(etl::string_view path);
    }

    /**
     * @brief Moves a file or a directory to another path. It does not replace what is under the new path
     * (ENTRY_EXISTS), and a directory can't go into itself (INVALID_PARAMETER).
     *
     * @return CROSS_FILESYSTEM when the paths are in two filesystems: the caller has to copy then. NO_ENTRY also
     * when no filesystem covers one of the paths. Both paths have to be absolute, not longer than MAX_PATH_LENGTH.
     */
    Status rename(etl::string_view oldPath, etl::string_view newPath);
}