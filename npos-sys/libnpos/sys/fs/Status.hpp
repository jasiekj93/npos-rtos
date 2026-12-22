#pragma once

/**
 * @file Status.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <libnpos/kernel/ipc/Message.hpp>

namespace npos::sys::fs
{
    enum Status : kernel::ipc::Message::Status
    {
        SUCCESS = 0,
        NO_ENTRY,               
        NOT_A_DIRECTORY,
        ENTRY_EXISTS,          
        IS_A_DIRECTORY,
        NO_MEMORY,              
        IO_ERROR,
        INVALID_PARAMETER,
        SYSTEM_ERROR,
        LOCKED,
        END_OF_DIRECTORY,
        NOT_EMPTY,
        CROSS_FILESYSTEM,

        // Set by the kernel, not by a filesystem: the port to send to does not exist, or does not know the request.
        MESSAGE_NOT_SUPPORTED = kernel::ipc::Message::MESSAGE_NOT_SUPPORTED,
        RECIPIENT_NOT_FOUND = kernel::ipc::Message::RECIPIENT_NOT_FOUND,
        RECIPIENT_IS_SENDER = kernel::ipc::Message::RECIPIENT_IS_SENDER,
    };
}
