#pragma once

/**
 * @file Type.hpp
 * @author Adrian Szczepanski
 * @date 29-09-2026
 */

#include <libnpos/sys/MessageTypes.hpp>

namespace npos::sys::dev::msg
{
    enum Type : kernel::ipc::Message::Type
    {
        OPEN = sys::msg::type::DEV,
        CLOSE,
        CLOCK,
        LED,
        HASH_PROCESS,
        BACKUP_REGISTERS,
        TRANSCIEVER,
    };
}