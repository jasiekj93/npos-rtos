#pragma once

/**
 * @file Close.hpp
 * @author Adrian Szczepanski
 * @date 11-12-2026
 */

#include <etl/string_view.h>

#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/sys/fs/msg/Type.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::sys::fs::msg::dir
{
    struct Close : kernel::ipc::Message
    {
        Close(Dir& dir)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::DIR_CLOSE;
            this->input.link.target = dir;
        }

        inline Dir getDir() const
        {
            return this->input.link.target;
        }

        inline fs::Status getStatus() const
        {
            return static_cast<fs::Status>(this->output.status);
        }

        inline Close& setStatus(fs::Status status)
        {
            this->output.status = static_cast<kernel::ipc::Message::Status>(status);
            return *this;
        }
    };

    static_assert(sizeof(Close) == sizeof(kernel::ipc::Message));
}