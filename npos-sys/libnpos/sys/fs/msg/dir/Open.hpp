#pragma once

/**
 * @file Open.hpp
 * @author Adrian Szczepanski
 * @date 11-12-2026
 */

#include <etl/string_view.h>

#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/sys/fs/msg/Type.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::sys::fs::msg::dir
{
    struct Open : kernel::ipc::Message
    {
        Open(etl::string_view path)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::DIR_OPEN;
            this->input.data = reinterpret_cast<const uint8_t*>(path.data());
            this->input.size = path.size();
        }

        inline etl::string_view getPath() const
        {
            return etl::string_view{reinterpret_cast<const char*>(this->input.data), this->input.size};
        }

        inline Dir getDir() const
        {
            return this->output.open.opened;
        }

        inline Open& setDir(Dir dir)
        {
            this->output.open.opened = dir;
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