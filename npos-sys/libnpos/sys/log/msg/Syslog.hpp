#pragma once

/**
 * @file Syslog.hpp
 * @author Adrian Szczepanski
 * @date 14-10-2026
 */

#include <etl/string_view.h>

#include <libnpos/sys/log/Log.hpp>
#include <libnpos/sys/log/msg/Type.hpp>

namespace npos::sys::log::msg
{
    struct Syslog : public kernel::ipc::Message
    {
        Syslog(Level level, etl::string_view message, bool overflow)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::SYSLOG;
            this->input.link.attributes.value = level;
            this->input.link.attributes.mode = overflow;
            this->input.data = reinterpret_cast<const uint8_t*>(message.data());
            this->input.size = message.size();
        }

        inline Level getLevel() const
        {
            return static_cast<Level>(this->input.link.attributes.value);
        }

        inline bool getOverflow() const
        {
            return this->input.link.attributes.mode;
        }

        inline etl::string_view getMessage() const
        {
            return etl::string_view(reinterpret_cast<const char*>(this->input.data), this->input.size);
        }
    };
}
