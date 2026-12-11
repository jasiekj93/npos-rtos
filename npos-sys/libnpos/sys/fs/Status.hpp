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
    };
}
