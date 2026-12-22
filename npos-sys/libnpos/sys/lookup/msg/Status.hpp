#pragma once

/**
 * @file Status.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <libnpos/kernel/ipc/Message.hpp>

namespace npos::sys::lookup::msg
{
    enum Status : kernel::ipc::Message::Status
    {
        SUCCESS = 0,
        NOT_FOUND,                  // no device with such name, no mount path that fits
        ALREADY_EXISTS,             // the name (path) is registered already
        NO_MEMORY,                  // the registry is full
        INVALID_NAME,               // empty, too long, or a path that does not start with '/' or ends with it
        CALLER_NOT_A_PORT,          // api functions can be called only from process() of a port
        UNKNOWN_REQUEST = 0xFD,
        LOOKUP_UNAVAILABLE = kernel::ipc::Message::RECIPIENT_NOT_FOUND,   // the Lookup port does not run (yet)
        CALLER_IS_LOOKUP = kernel::ipc::Message::RECIPIENT_IS_SENDER,     // the Lookup port can't send requests to itself
    };
}
