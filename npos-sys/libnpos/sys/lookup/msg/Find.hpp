#pragma once

/**
 * @file Find.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/string_view.h>

#include <libnpos/sys/lookup/msg/Type.hpp>
#include <libnpos/sys/lookup/msg/Status.hpp>

namespace npos::sys::lookup::msg
{
    /**
     * @brief Finds the owner of a device name (the exact name) or of a path (the longest mount path that fits).
     * The result is the Oid of the registered port and the number of characters of the name taken by the owner:
     * the whole name of a device, the length of the mount path for a path, and 0 for the mount path "/".
     * So the rest of the path, which the filesystem gets, is empty or starts with '/'.
     * The name has to stay valid until the response.
     */
    struct Find : kernel::ipc::Message
    {
        Find(Kind kind, etl::string_view name)
            : kernel::ipc::Message{}
        {
            this->type = (kind == Kind::DEVICE) ? msg::Type::FIND_DEVICE : msg::Type::FIND_PATH;
            this->input.data = reinterpret_cast<const uint8_t*>(name.data());
            this->input.size = name.size();
        }

        inline Kind getKind() const
        {
            return (this->type == msg::Type::FIND_DEVICE) ? Kind::DEVICE : Kind::PATH;
        }

        inline etl::string_view getName() const
        {
            return etl::string_view(reinterpret_cast<const char*>(this->input.data), this->input.size);
        }

        inline kernel::ipc::Oid getFound() const
        {
            return this->output.open.opened;
        }

        inline size_t getConsumedLength() const
        {
            return this->output.open.size;
        }

        inline Find& setFound(kernel::ipc::Oid oid, size_t consumedLength)
        {
            this->output.open.opened = oid;
            this->output.open.size = consumedLength;
            return *this;
        }

        inline msg::Status getStatus() const
        {
            return static_cast<msg::Status>(this->output.status);
        }

        inline Find& setStatus(msg::Status status)
        {
            this->output.status = status;
            return *this;
        }
    };

    static_assert(sizeof(Find) == sizeof(kernel::ipc::Message));
}
