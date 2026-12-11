#pragma once

/**
 * @file Transciever.hpp
 * @author Adrian Szczepanski
 * @date 02-10-2026
 */

#include <etl/span.h>

#include <libnpos/sys/dev/msg/Type.hpp>
#include <libnpos/sys/dev/Api.hpp>

namespace npos::sys::dev::msg
{
    struct Transciever : public kernel::ipc::Message
    {
        enum Operation : kernel::ipc::Message::Input::ReadWrite::Mode
        {
            READ,
            WRITE
        };

        using Length = kernel::ipc::Message::Input::ReadWrite::Length;

        Transciever(Device& dev, Operation operation, Length length, etl::span<uint8_t> buffer)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::TRANSCIEVER;
            this->input.link.target = dev;
            this->input.readWrite.mode = operation;
            this->input.readWrite.length = length;

            if(operation == READ)
            {
                this->output.data = buffer.data();
                this->output.size = length;
            }
            else
            {
                this->input.data = buffer.data();
                this->input.size = length;
            }
        }

        inline Operation getOperation() const
        {
            return static_cast<Operation>(this->input.readWrite.mode);
        }

        inline Length getInputLength() const
        {
            return this->input.readWrite.length;
        }

        inline Length getOutputLength() const
        {
            return this->output.readWrite.length;
        }

        inline Transciever& setOutputLength(Length length)
        {
            this->output.readWrite.length = length;
            return *this;
        }

        inline dev::Status getStatus() const
        {
            return static_cast<dev::Status>(this->output.status);
        }

        inline Transciever& setStatus(dev::Status status)
        {
            this->output.status = static_cast<kernel::ipc::Message::Status>(status);
            return *this;
        }

        inline etl::span<const uint8_t> getInputBuffer() const
        {
            return etl::span<const uint8_t>(this->input.data, this->input.size);
        }

        inline etl::span<uint8_t> getOutputBuffer() const
        {
            return etl::span<uint8_t>(this->output.data, this->output.size);
        }
    };
}