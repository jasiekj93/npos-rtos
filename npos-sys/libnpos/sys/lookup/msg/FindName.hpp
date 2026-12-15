#pragma once

/**
 * @file FindName.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <etl/span.h>
#include <etl/string_view.h>

#include <libnpos/sys/lookup/msg/Type.hpp>
#include <libnpos/sys/lookup/msg/Status.hpp>

namespace npos::sys::lookup::msg
{
    /**
     * @brief Finds a name the port registered, the other way round than Find. A device name is preferred
     * to a mount path, so a driver port is shown as "uart0" and not as the path of a filesystem it does not own.
     * When a port registered many names, the first one is the answer.
     * The name is copied to the buffer of the caller, which has to stay valid until the response.
     */
    struct FindName : kernel::ipc::Message
    {
        FindName(kernel::ipc::PortId port, etl::span<char> buffer)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::FIND_NAME;
            this->input.link.target = {port, kernel::ipc::NULL_OBJECT};
            this->output.data = reinterpret_cast<uint8_t*>(buffer.data());
            this->output.size = buffer.size();
        }

        inline kernel::ipc::PortId getPort() const
        {
            return this->input.link.target.port;
        }

        inline etl::span<char> getBuffer() const
        {
            return etl::span<char>(reinterpret_cast<char*>(this->output.data), this->output.size);
        }

        inline etl::string_view getName() const
        {
            return etl::string_view(reinterpret_cast<const char*>(this->output.data), this->output.readWrite.length);
        }

        // False when the name does not fit in the buffer of the caller (nothing is copied then).
        bool setName(etl::string_view name)
        {
            auto buffer = getBuffer();

            if(name.size() > buffer.size())
                return false;

            for(size_t i = 0; i < name.size(); ++i)
                buffer[i] = name[i];

            this->output.readWrite.length = name.size();
            return true;
        }

        inline msg::Status getStatus() const
        {
            return static_cast<msg::Status>(this->output.status);
        }

        inline FindName& setStatus(msg::Status status)
        {
            this->output.status = status;
            return *this;
        }
    };

    static_assert(sizeof(FindName) == sizeof(kernel::ipc::Message));
}
