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
     * Rules of all the functions: the paths are absolute and normalized (see console::utils::text::resolve()), nothing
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
            Status copy(etl::string_view oldPath, etl::string_view newPath);

            // Renames the file, and copies it and removes the old one when the paths are in two filesystems.
            Status move(etl::string_view oldPath, etl::string_view newPath);

            /**
             * Reads the whole file to the output. INVALID_PARAMETER when it does not fit, then nothing is read.
             * `bytesRead` is the size of the file when the status is SUCCESS, 0 otherwise.
             */
            Status read(etl::string_view pathToFile, etl::span<uint8_t> output, size_t& bytesRead);

            /**
             * Writes the input to an existing file: replaces its content, or adds the input to the end with `append`.
             * The file is not created (NO_ENTRY).
             */
            Status write(etl::string_view pathToFile, etl::span<const uint8_t> input, bool append);
        }

        namespace dir
        {
            // Counts the entries of the directory, "." and ".." are not counted, nor are the entries of subdirectories.
            Status count(etl::string_view path, size_t& count);

            /**
             * Copies the directory with everything in it. The new directory must not exist. It does not fit into
             * itself ("/a" to "/a/b" is INVALID_PARAMETER). Only one directory is open at a time, so a directory
             * of n entries takes n^2 reads, and a level of the recursion takes about 400 bytes of the stack.
             */
            Status copy(etl::string_view oldPath, etl::string_view newPath);

            // Renames the directory, and copies it and removes the old one when the paths are in two filesystems.
            Status move(etl::string_view oldPath, etl::string_view newPath);

            // Removes the directory with everything in it. The root "/" is refused (INVALID_PARAMETER).
            Status remove(etl::string_view path);
        }
    }
}