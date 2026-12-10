#pragma once

/**
 * @file Type.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <cstdint>

#include <libnpos/kernel/ipc/Message.hpp>

namespace npos::sys::lookup::msg
{
    // Types of the messages understood by the Lookup port. They must not repeat the types of other messages.
    enum Type : kernel::ipc::Message::Type
    {
        REGISTER_DEVICE = 0x0100,   // a port gives a device name to itself
        REGISTER_PATH,              // a port (filesystem) mounts itself under a path, e.g. "/" or "/ram"
        FIND_DEVICE,                // finds the port of a device by the exact name
        FIND_PATH,                  // finds the filesystem with the longest mount path of the given path
    };

    enum class Kind : uint8_t
    {
        DEVICE,
        PATH,
    };
}
