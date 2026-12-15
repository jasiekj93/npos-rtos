#pragma once

/**
 * @file Api.hpp
 * @author Adrian Szczepanski
 * @date 15-12-2026
 */

#include <etl/string.h>
#include <etl/span.h>

#include <libnpos/sys/dev/Sha.hpp>
#include <libnpos/mdlwr/Status.hpp>

namespace npos::mdlwr
{
    namespace dev
    {
        /**
         * @brief SHA-256 of a file, computed by a hash device. Opens the device and the file for the time of the call.
         * Call it from process() of a port.
         */
        Status computeHash(etl::string_view hashName, etl::string_view path, sys::dev::Sha256& sha);
    }

    /**
     * @note Rules of all the functions: the paths are absolute and normalized (see console::utils::text::resolve()), nothing
     * that exists is replaced (ENTRY_EXISTS), and what was done before an error stays done.
     */
    namespace fs
    {
        namespace file
        {
            /**
             * Copies a file. The new file must not exist (ENTRY_EXISTS, also when the paths are the same). A copy that
             * fails is removed, as it was made here. Both files are open at once, so the filesystem needs two slots
             * of files when the paths are in one filesystem.
             */

            /**
             * @brief Copy a file from the old path to the new path.
             * 
             * @param oldPath The path of the source file.
             * @param newPath The path of the destination file.
             * @return Status The status of the operation.
             */
            Status copy(etl::string_view oldPath, etl::string_view newPath);

            /**
             * @brief Move a file from the old path to the new path. If the paths are in different filesystems, it copies the file and removes the old one.
             * 
             * @param oldPath The path of the source file.
             * @param newPath The path of the destination file.
             * @return Status The status of the operation.
             */
            Status move(etl::string_view oldPath, etl::string_view newPath);

            /**
             * @brief Reads the whole file to the output. INVALID_PARAMETER when it does not fit, then nothing is read.
             * 
             * @param pathToFile The path of the file to read.
             * @param output The buffer to store the file content.
             * @param bytesRead The number of bytes read from the file.
             * @return Status The status of the operation.
             */
            Status read(etl::string_view pathToFile, etl::span<uint8_t> output, size_t& bytesRead);

            /**
             * @brief Writes the input to an existing file: replaces its content, or adds the input to the end with `append`.
             * The file is not created (NO_ENTRY).
             * 
             * @param pathToFile The path of the file to write to.
             * @param input The buffer containing the data to write.
             * @param append Whether to append to the file or overwrite it.
             * @return Status The status of the operation.
             */
            Status write(etl::string_view pathToFile, etl::span<const uint8_t> input, bool append);
        }

        namespace dir
        {
            /**
             * @brief Counts the entries of the directory. "." and ".." are not counted, nor are the entries of subdirectories.
             * 
             * @param path The path of the directory to count.
             * @param count The number of entries in the directory.
             * @return Status The status of the operation.
             */
            Status count(etl::string_view path, size_t& count);

            /**
             * @brief Copies the directory with everything in it. The new directory must not exist. It does not fit into
             * itself ("/a" to "/a/b" is INVALID_PARAMETER). Only one directory is open at a time, so a directory
             * of n entries takes n^2 reads, and a level of the recursion takes about 400 bytes of the stack.
             * 
             * @param oldPath The path of the source directory.
             * @param newPath The path of the destination directory.
             * @return Status The status of the operation.
             */
            Status copy(etl::string_view oldPath, etl::string_view newPath);

            /**
             * @brief Renames the directory, and copies it and removes the old one when the paths are in two filesystems.
             * 
             * @param oldPath The path of the source directory.
             * @param newPath The path of the destination directory.
             * @return Status The status of the operation.
             */
            Status move(etl::string_view oldPath, etl::string_view newPath);

            /**
             * @brief Removes the directory with everything in it. The root "/" is refused (INVALID_PARAMETER).
             * 
             * @param path The path of the directory to remove.
             * @return Status The status of the operation.
             */
            Status remove(etl::string_view path);
        }
    }
}