#pragma once

/**
 * @file Open.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/string_view.h>

#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/sys/fs/Flags.hpp>
#include <libnpos/sys/fs/msg/Type.hpp>
#include <libnpos/sys/fs/msg/Status.hpp>

namespace npos::sys::fs::msg::file
{
    /**
     * @brief Request to the filesystem to open a file. It is sent straight to the port of the filesystem found
     * by the Lookup, with the whole path ("/ram/a.txt"): the filesystem knows its mount path and takes it off.
     * The path has to stay valid until the response, and it is not copied, so it is null terminated only when
     * the caller's string is.
     * The response has the Oid of the open file, which is used in the next requests.
     */
    struct Open : kernel::ipc::Message
    {
        Open(etl::string_view path, Flags flags)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::FILE_OPEN;
            this->input.data = reinterpret_cast<const uint8_t*>(path.data());
            this->input.size = path.size();
            this->input.open.flags = flags;
        }

        inline etl::string_view getPath() const
        {
            return etl::string_view(reinterpret_cast<const char*>(this->input.data), this->input.size);
        }

        inline Flags getFlags() const
        {
            return static_cast<Flags>(this->input.open.flags);
        }

        inline kernel::ipc::Oid getFile() const
        {
            return this->output.open.opened;
        }

        inline Open& setFile(kernel::ipc::Oid file)
        {
            this->output.open.opened = file;
            return *this;
        }

        inline msg::Status getStatus() const
        {
            return static_cast<msg::Status>(this->output.status);
        }

        inline Open& setStatus(msg::Status status)
        {
            this->output.status = status;
            return *this;
        }
    };
}
