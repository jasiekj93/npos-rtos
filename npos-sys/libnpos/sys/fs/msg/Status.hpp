#pragma once

/**
 * @file Status.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <libnpos/kernel/ipc/Message.hpp>

namespace npos::sys::fs::msg
{
    enum Status : kernel::ipc::Message::Status
    {
        SUCCESS = 0,
        NO_ENTRY,               // there is no such file
        ENTRY_EXISTS,           // the file exists, and the flags say it must not (EXCLUSIVE)
        IS_A_DIRECTORY,
        NO_MEMORY,              // too many files are open
        IO_ERROR,
        INVALID_PARAMETER,
    };
}
