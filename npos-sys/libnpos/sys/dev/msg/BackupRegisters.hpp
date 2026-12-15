#pragma once

/**
 * @file BackupRegisters.hpp
 * @author Adrian Szczepanski
 * @date 02-10-2026
 */

#include <libnpos/sys/dev/msg/Type.hpp>
#include <libnpos/sys/dev/Api.hpp>

namespace npos::sys::dev::msg
{
    struct BackupRegisters : public kernel::ipc::Message
    {
        enum Operation : kernel::ipc::Message::Input::ReadWrite::Mode
        {
            READ,
            WRITE
        };

        using Value = uint32_t;
        using Register = uint8_t;

        BackupRegisters(Device& dev, Operation operation, Register reg, Value& value)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::BACKUP_REGISTERS;
            this->input.link.target = dev;
            this->input.readWrite.mode = operation;
            // Not the offset: it overlaps the target of the link.
            this->input.readWrite.length = reg;
            this->output.data = reinterpret_cast<uint8_t*>(&value);
            this->output.size = sizeof(Value);
        }

        inline Device getDevice() const
        {
            return this->input.link.target;
        }

        inline Operation getOperation() const
        {
            return static_cast<Operation>(this->input.readWrite.mode);
        }

        inline Register getRegister() const
        {
            return static_cast<Register>(this->input.readWrite.length);
        }

        inline dev::Status getStatus() const
        {
            return static_cast<dev::Status>(this->output.status);
        }

        inline BackupRegisters& setStatus(dev::Status status)
        {
            this->output.status = static_cast<kernel::ipc::Message::Status>(status);
            return *this;
        }

        inline Value& getValue() const
        {
            return reinterpret_cast<Value&>(*(this->output.data));
        }

        inline BackupRegisters& setValue(Value value)
        {
            if(this->output.data != nullptr)
                *reinterpret_cast<Value*>(this->output.data) = value;

            return *this;
        }
    };
}