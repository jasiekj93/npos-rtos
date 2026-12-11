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
        Status open(File&, etl::string_view path, Flags);
        Status close(File&);
        Status remove(etl::string_view path);

        Status read(File&, etl::span<uint8_t> buffer, size_t maxLength, size_t& bytesRead);
        Status write(File&, etl::span<const uint8_t> buffer);
    }

    namespace dir
    {
        Status open(Dir&, etl::string_view path);
        Status close(Dir&);

        Status read(Dir&, Info& entry);
        Status make(etl::string_view path);
        Status remove(etl::string_view path);
         
    }
}