#pragma once

/**
 * @file Open.hpp
 * @author Adrian Szczepanski
 * @date 29-09-2026
 */

#include <etl/string_view.h>

#include <libnpos/sys/dev/msg/Type.hpp>
#include <libnpos/sys/dev/Api.hpp>

namespace npos::sys::dev::msg
{
    struct Open : public kernel::ipc::Message
    {
        Open(etl::string_view name)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::OPEN;
            this->input.data = reinterpret_cast<const uint8_t*>(name.data());
            this->input.size = name.size();
        }

        inline etl::string_view getName() const
        {
            return etl::string_view(reinterpret_cast<const char*>(this->input.data), this->input.size);
        }

        inline Device getOpened() const
        {
            return this->output.open.opened;
        }

        inline Open& setOpened(Device dev)
        {
            this->output.open.opened = dev;
            return *this;
        }

        inline dev::Status getStatus() const
        {
            return static_cast<dev::Status>(this->output.status);
        }

        inline Open& setStatus(dev::Status status)
        {
            this->output.status = static_cast<kernel::ipc::Message::Status>(status);
            return *this;
        }
    };
}