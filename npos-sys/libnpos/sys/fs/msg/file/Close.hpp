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

namespace npos::sys::fs::msg::file
{
    struct Close : kernel::ipc::Message
    {
        Close(File& file)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::FILE_CLOSE;
            this->input.link.target = file;
        }

        inline File getFile() const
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