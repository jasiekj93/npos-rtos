#include "Api.hpp"

#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/sys/lookup/Api.hpp>

#include <libnpos/sys/dev/msg/BackupRegisters.hpp>
#include <libnpos/sys/dev/msg/Clock.hpp>
#include <libnpos/sys/dev/msg/Close.hpp>
#include <libnpos/sys/dev/msg/Hash.hpp>
#include <libnpos/sys/dev/msg/Led.hpp>
#include <libnpos/sys/dev/msg/Open.hpp>
#include <libnpos/sys/dev/msg/Transciever.hpp>

namespace npos::sys::dev
{
    Status open(Device& dev, etl::string_view path)
    {
        auto* port = kernel::ipc::SystemBus::getCurrentPort();

        if(port == nullptr)
            return Status::SYSTEM_ERROR;

        kernel::ipc::Oid device = kernel::ipc::NULL_OID;
        if(lookup::api::findDevice(path, device) != lookup::msg::SUCCESS)
            return Status::NO_DEVICE;

        msg::Open message(device);
        port->send(message, device.port);

        auto status = message.getStatus();

        if(status == Status::SUCCESS)
            dev = message.getOpened();

        return status;
    }
    
    Status close(Device& dev)
    {
        auto* port = kernel::ipc::SystemBus::getCurrentPort();

        if(port == nullptr)
            return Status::SYSTEM_ERROR;

        msg::Close message(dev);
        port->send(message, dev.port);

        auto status = message.getStatus();

        if(status == Status::SUCCESS)
            dev = kernel::ipc::NULL_OID;

        return status;
    }

    namespace clock
    {
        Status getTime(Device& dev, Timestamp& timestamp)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::Clock message(dev, msg::Clock::Operation::GET_TIME);
            port->send(message, dev.port);

            auto status = message.getStatus();

            if(status == Status::SUCCESS)
                timestamp = message.getOutputTimestamp();

            return status;
        }

        Status setTime(Device& dev, const Timestamp& timestamp)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::Clock message(dev, msg::Clock::Operation::SET_TIME, timestamp);
            port->send(message, dev.port);

            return message.getStatus();
        }
    }

    namespace led
    {
        Status on(Device& dev, unsigned ledId)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::Led message(dev, ledId, msg::Led::Operation::ON);
            port->send(message, dev.port);

            return message.getStatus();
        }

        Status off(Device& dev, unsigned ledId)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::Led message(dev, ledId, msg::Led::Operation::OFF);
            port->send(message, dev.port);

            return message.getStatus();
        }

        Status toggle(Device& dev, unsigned ledId)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::Led message(dev, ledId, msg::Led::Operation::TOGGLE);
            port->send(message, dev.port);

            return message.getStatus();
        }
    }

    namespace hash
    {
        Status compute(Device& dev, etl::span<const uint8_t> input, etl::span<uint8_t> output)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::Hash message(dev, msg::Hash::Operation::COMPUTE, input, output);
            port->send(message, dev.port);

            return message.getStatus();
        }

        Status accumulate(Device& dev, etl::span<const uint8_t> input)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::Hash message(dev, msg::Hash::Operation::ACCUMULATE, input);
            port->send(message, dev.port);

            return message.getStatus();
        }

        Status accumulateEnd(Device& dev, etl::span<const uint8_t> input, Sha256& output)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::Hash message(dev, msg::Hash::Operation::ACCUMULATE_END, input, output);
            port->send(message, dev.port);

            return message.getStatus();
        }
    }

    namespace backup
    {
        Status read(Device& dev, uint8_t reg, uint32_t& output)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::BackupRegisters message(dev, msg::BackupRegisters::Operation::READ, reg, output);
            port->send(message, dev.port);

            return message.getStatus();
        }

        Status write(Device& dev, uint8_t reg, uint32_t input)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::BackupRegisters message(dev, msg::BackupRegisters::Operation::WRITE, reg, input);
            port->send(message, dev.port);

            return message.getStatus();
        }
    }

    namespace transciever
    {
        Status read(Device& dev, size_t maxLength, etl::span<uint8_t> output, size_t& bytesRead)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::Transciever message(dev, msg::Transciever::Operation::READ, maxLength, output);
            port->send(message, dev.port);

            bytesRead = message.getOutputLength();
            return message.getStatus();
        }

        Status write(Device& dev, etl::span<const uint8_t> input)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::Transciever message(dev, msg::Transciever::Operation::WRITE, input.size(), reinterpret_cast<etl::span<uint8_t>&>(input));
            port->send(message, dev.port);

            return message.getStatus();
        }
    }
}
