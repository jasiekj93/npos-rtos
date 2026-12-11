#pragma once

/**
 * @file Clock.hpp
 * @author Adrian Szczepanski
 * @date 27-09-2026
 */

#include <libnpos/sys/dev/msg/Type.hpp>
#include <libnpos/sys/dev/Timestamp.hpp>
#include <libnpos/sys/dev/Api.hpp>

namespace npos::sys::dev::msg
{
    struct Clock : public kernel::ipc::Message
    {
        enum Operation : kernel::ipc::Message::Input::Attributes::Mode
        {
            GET_TIME,
            SET_TIME
        };

        Clock(Device& dev, Operation operation, Timestamp timestamp = 0)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::CLOCK;
            this->input.link.target = dev;
            this->input.attributes.mode = operation;
            this->input.attributes.value = timestamp;
        }

        inline Device getDevice() const
        {
            return this->input.link.target;
        }

        inline Timestamp getInputTimestamp() const
        {
            return this->input.attributes.value;
        }

        inline Timestamp getOutputTimestamp() const
        {
            return this->output.attributes.value;
        }

        inline Clock& setOutputTimestamp(Timestamp timestamp)
        {
            this->output.attributes.value = timestamp;
            return *this;
        }

        inline Operation getOperation() const
        {
            return static_cast<Operation>(this->input.attributes.mode);
        }

        inline dev::Status getStatus() const
        {
            return static_cast<dev::Status>(this->output.status);
        }

        inline Clock& setStatus(dev::Status status)
        {
            this->output.status = static_cast<kernel::ipc::Message::Status>(status);
            return *this;
        }
    };
}