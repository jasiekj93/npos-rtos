#pragma once

/**
 * @file Api.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/string.h>
#include <etl/optional.h>

#include <libnpos/kernel/ipc/Oid.hpp>
#include <libnpos/sys/fs/Flags.hpp>

namespace npos::sys::fs
{
    namespace file
    {
        /**
         * @brief Opens a file: asks the Lookup which filesystem is mounted under the path, then sends the open
         * request to it (two messages). Call it from process() of a port.
         *
         * @return Oid of the open file, or nothing when the caller is not a port, the Lookup does not run,
         * no filesystem covers the path or the filesystem refused. The reason is not reported yet.
         */
        etl::optional<kernel::ipc::Oid> open(etl::string_view name, Flags);
    }
}