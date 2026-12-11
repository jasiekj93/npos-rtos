#pragma once

/**
 * @file Type.hpp
 * @author Adrian Szczepanski
 * @date 14-10-2026
 */

#include <libnpos/sys/MessageTypes.hpp>

namespace npos::sys::log::msg
{
    enum Type : kernel::ipc::Message::Type
    {
        SYSLOG = sys::msg::type::LOG,
    };
}
