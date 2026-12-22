#pragma once

#include <libnpos/sys/fs/Status.hpp>
#include <libnpos/sys/dev/Status.hpp>

namespace npos::mdlwr
{
    enum Status : kernel::ipc::Message::Status
    {
        SUCCESS = 0,
        INIT_FAILURE,
        INVALID_OPERATION,
        INVALID_PARAMETER,
        LOCKED,
        NOT_INITIALIZED,
        DEVICE_ERROR,
        BUSY,
        ALREADY_OPENED,
        NO_DEVICE,
        SYSTEM_ERROR,

        NO_ENTRY,               
        NOT_A_DIRECTORY,
        ENTRY_EXISTS,          
        IS_A_DIRECTORY,
        NO_MEMORY,              
        IO_ERROR,
        END_OF_DIRECTORY,
        NOT_EMPTY, 
        CROSS_FILESYSTEM,

        NOT_SUPPORTED = kernel::ipc::Message::MESSAGE_NOT_SUPPORTED,
        RECIPIENT_NOT_FOUND = kernel::ipc::Message::RECIPIENT_NOT_FOUND,
        RECIPIENT_IS_SENDER = kernel::ipc::Message::RECIPIENT_IS_SENDER,
    };

    Status fromFsStatus(sys::fs::Status fsStatus);
    Status fromDevStatus(sys::dev::Status devStatus);

    // A short text for a message to the user: "no such file or directory".
    const char* describe(Status status);
}