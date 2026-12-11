#pragma once

/**
 * @file Hash.hpp
 * @author Adrian Szczepanski
 * @date 01-10-2026
 */

#include <etl/span.h>

#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/sys/dev/msg/Type.hpp>
#include <libnpos/sys/dev/Api.hpp>

namespace npos::sys::dev::msg
{
    struct Hash : public kernel::ipc::Message
    {
        enum Operation : kernel::ipc::Message::Input::Attributes::Mode
        {
            COMPUTE,
            ACCUMULATE,
            ACCUMULATE_END
        };

        Hash(Device& dev, Operation operation, etl::span<const uint8_t> input, etl::span<uint8_t> output = {})
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::HASH;
            this->input.link.target = dev;
            this->input.readWrite.mode = operation;
            this->input.readWrite.offset = 0;
            this->input.readWrite.length = input.size();
            this->input.data = input.data();
            this->input.size = input.size();
            this->output.data = output.data();
            this->output.size = output.size();
        }

        inline Device getDevice() const
        {
            return this->input.link.target;
        }

        inline Operation getOperation() const
        {
            return static_cast<Operation>(this->input.readWrite.mode);
        }

        inline etl::span<const uint8_t> getInput() const
        {
            return etl::span<const uint8_t>(this->input.data, this->input.size);
        }

        inline etl::span<uint8_t> getOutput() const
        {
            return etl::span<uint8_t>(this->output.data, this->output.size);
        }

        inline dev::Status getStatus() const
        {
            return static_cast<dev::Status>(this->output.status);
        }

        inline Hash& setStatus(dev::Status status)
        {
            this->output.status = static_cast<kernel::ipc::Message::Status>(status);
            return *this;
        }
    };
}