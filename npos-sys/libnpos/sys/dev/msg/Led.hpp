#pragma once

/**
 * @file Led.hpp
 * @author Adrian Szczepanski
 * @date 24-09-2026
 */

#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/sys/dev/msg/Type.hpp>
#include <libnpos/sys/dev/Api.hpp>

namespace npos::sys::dev::msg
{
    struct Led : public kernel::ipc::Message
    {
        using Id = kernel::ipc::Message::Input::Attributes::Value;

        enum Operation : kernel::ipc::Message::Input::Attributes::Mode
        {
            OFF,
            ON,
            TOGGLE
        };

        Led(Device& dev, Id ledId, Operation operation)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::LED; 
            this->input.link.target = dev;
            this->input.attributes.mode = operation;
            this->input.attributes.value = ledId;
        }

        inline Device getDevice() const
        {
            return this->input.link.target;
        }

        inline Id getId() const
        {
            return static_cast<Id>(this->input.attributes.value);
        }

        inline Operation getOperation() const
        {
            return static_cast<Operation>(this->input.attributes.mode);
        }

        inline dev::Status getStatus() const
        {
            return static_cast<dev::Status>(this->output.status);
        }

        inline Led& setStatus(dev::Status status)
        {
            this->output.status = static_cast<kernel::ipc::Message::Status>(status);
            return *this;
        }
    };
}