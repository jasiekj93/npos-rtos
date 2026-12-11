#pragma once

/**
 * @file Close.hpp
 * @author Adrian Szczepanski
 * @date 13-11-2026
 */

#include <libnpos/sys/dev/msg/Type.hpp>
#include <libnpos/sys/dev/Api.hpp>

namespace npos::sys::dev::msg
{
    struct Close : public kernel::ipc::Message
    {
        Close(Device& dev)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::CLOSE;
            this->input.link.target = dev;
        }

        inline dev::Status getStatus() const
        {
            return static_cast<dev::Status>(this->output.status);
        }

        inline Close& setStatus(dev::Status status)
        {
            this->output.status = static_cast<kernel::ipc::Message::Status>(status);
            return *this;
        }
    };
}