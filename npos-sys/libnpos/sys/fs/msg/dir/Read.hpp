#pragma once

/**
 * @file Read.hpp
 * @author Adrian Szczepanski
 * @date 11-12-2026
 */

#include <etl/string_view.h>

#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/sys/fs/msg/Type.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::sys::fs::msg::dir
{
    struct Read : kernel::ipc::Message
    {
        Read(Dir& dir, Info& entry)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::DIR_READ;
            this->input.link.target = dir;
            this->output.data = reinterpret_cast<uint8_t*>(&entry);
            this->output.size = sizeof(Info);
        }

        inline Dir getDir() const
        {
            return this->input.link.target;
        }

        inline Info& getEntry() const
        {
            return *reinterpret_cast<Info*>(this->output.data);
        }

        inline fs::Status getStatus() const
        {
            return static_cast<fs::Status>(this->output.status);
        }

        inline Read& setStatus(fs::Status status)
        {
            this->output.status = static_cast<kernel::ipc::Message::Status>(status);
            return *this;
        }
    };

    static_assert(sizeof(Read) == sizeof(kernel::ipc::Message));
}