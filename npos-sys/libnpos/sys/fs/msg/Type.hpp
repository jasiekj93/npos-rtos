#pragma once

/**
 * @file Type.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <libnpos/kernel/ipc/Message.hpp>

namespace npos::sys::fs::msg
{
    // Must not repeat the types of other messages (the Lookup uses 0x0100...).
    enum Type : kernel::ipc::Message::Type
    {
        FILE_OPEN = 0x0300,
    };
}
