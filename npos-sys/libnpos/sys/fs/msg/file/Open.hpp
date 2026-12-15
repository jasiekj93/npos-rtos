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
#include <libnpos/sys/fs/Api.hpp>

namespace npos::sys::fs::msg::file
{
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

        inline File getFile() const
        {
            return this->output.open.opened;
        }

        inline Open& setFile(File file)
        {
            this->output.open.opened = file;
            return *this;
        }

        inline size_t getSize() const
        {
            return this->output.open.size;
        }

        inline Open& setSize(size_t size)
        {
            this->output.open.size = size;
            return *this;
        }

        inline fs::Status getStatus() const
        {
            return static_cast<fs::Status>(this->output.status);
        }

        inline Open& setStatus(fs::Status status)
        {
            this->output.status = static_cast<kernel::ipc::Message::Status>(status);
            return *this;
        }
    };

    static_assert(sizeof(Open) == sizeof(kernel::ipc::Message));
}
