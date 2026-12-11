#pragma once

/**
 * @file Register.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/string_view.h>

#include <libnpos/sys/lookup/msg/Type.hpp>
#include <libnpos/sys/lookup/msg/Status.hpp>

namespace npos::sys::lookup::msg
{
    /**
     * @brief Registers the name of a device or the mount path of a filesystem for the port that sends the message.
     * The port is taken from the sender, so one port can't register a name for another. The object lets a port
     * that serves many devices tell them apart. The name has to stay valid until the response.
     */
    struct Register : kernel::ipc::Message
    {
        Register(Kind kind, etl::string_view name, kernel::ipc::ObjectId object = kernel::ipc::NULL_OBJECT)
            : kernel::ipc::Message{}
        {
            this->type = (kind == Kind::DEVICE) ? msg::Type::REGISTER_DEVICE : msg::Type::REGISTER_PATH;
            this->input.data = reinterpret_cast<const uint8_t*>(name.data());
            this->input.size = name.size();
            this->input.link.target = {kernel::ipc::NULL_PORT, object};
        }

        inline Kind getKind() const
        {
            return (this->type == msg::Type::REGISTER_DEVICE) ? Kind::DEVICE : Kind::PATH;
        }

        inline etl::string_view getName() const
        {
            return etl::string_view(reinterpret_cast<const char*>(this->input.data), this->input.size);
        }

        inline kernel::ipc::ObjectId getObject() const
        {
            return this->input.link.target.object;
        }

        inline msg::Status getStatus() const
        {
            return static_cast<msg::Status>(this->output.status);
        }

        inline Register& setStatus(msg::Status status)
        {
            this->output.status = status;
            return *this;
        }
    };

    static_assert(sizeof(Register) == sizeof(kernel::ipc::Message));
}
