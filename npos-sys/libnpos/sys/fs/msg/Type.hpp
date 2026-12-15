#pragma once

/**
 * @file Type.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <libnpos/sys/MessageTypes.hpp>

namespace npos::sys::fs::msg
{
    enum Type : kernel::ipc::Message::Type
    {
        FILE_OPEN = sys::msg::type::FS,
        FILE_CLOSE,
        FILE_READ,
        FILE_WRITE,
        FILE_REMOVE,
        DIR_OPEN,
        DIR_CLOSE,
        DIR_READ,
        DIR_REMOVE,
        DIR_MAKE,
        RENAME,
    };
}
