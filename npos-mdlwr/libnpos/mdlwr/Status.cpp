#include "Status.hpp"

namespace npos::mdlwr
{
    Status fromFsStatus(sys::fs::Status fsStatus)
    {
        switch(fsStatus)
        {
            case sys::fs::Status::SUCCESS: return Status::SUCCESS;
            case sys::fs::Status::NO_ENTRY: return Status::NO_ENTRY;
            case sys::fs::Status::NOT_A_DIRECTORY: return Status::NOT_A_DIRECTORY;
            case sys::fs::Status::ENTRY_EXISTS: return Status::ENTRY_EXISTS;
            case sys::fs::Status::IS_A_DIRECTORY: return Status::IS_A_DIRECTORY;
            case sys::fs::Status::NO_MEMORY: return Status::NO_MEMORY;
            case sys::fs::Status::IO_ERROR: return Status::IO_ERROR;
            case sys::fs::Status::INVALID_PARAMETER: return Status::INVALID_PARAMETER;
            case sys::fs::Status::SYSTEM_ERROR: return Status::SYSTEM_ERROR;
            case sys::fs::Status::LOCKED: return Status::LOCKED;
            case sys::fs::Status::END_OF_DIRECTORY: return Status::END_OF_DIRECTORY;
            case sys::fs::Status::NOT_EMPTY: return Status::NOT_EMPTY;
            case sys::fs::Status::CROSS_FILESYSTEM: return Status::CROSS_FILESYSTEM;
            case sys::fs::Status::MESSAGE_NOT_SUPPORTED: return Status::NOT_SUPPORTED;
            case sys::fs::Status::RECIPIENT_NOT_FOUND: return Status::RECIPIENT_NOT_FOUND;
            case sys::fs::Status::RECIPIENT_IS_SENDER: return Status::RECIPIENT_IS_SENDER;
            default: return Status::NOT_SUPPORTED;
        }
    }

    Status fromDevStatus(sys::dev::Status devStatus)
    {
        switch(devStatus)
        {
            case sys::dev::Status::SUCCESS: return Status::SUCCESS;
            case sys::dev::Status::INIT_FAILURE: return Status::INIT_FAILURE;
            case sys::dev::Status::INVALID_OPERATION: return Status::INVALID_OPERATION;
            case sys::dev::Status::INVALID_PARAMETER: return Status::INVALID_PARAMETER;
            case sys::dev::Status::LOCKED: return Status::LOCKED;
            case sys::dev::Status::NOT_INITIALIZED: return Status::NOT_INITIALIZED;
            case sys::dev::Status::DEVICE_ERROR: return Status::DEVICE_ERROR;
            case sys::dev::Status::BUSY: return Status::BUSY;
            case sys::dev::Status::ALREADY_OPENED: return Status::ALREADY_OPENED;
            case sys::dev::Status::NO_DEVICE: return Status::NO_DEVICE;
            case sys::dev::Status::SYSTEM_ERROR: return Status::SYSTEM_ERROR;
            case sys::dev::Status::NOT_SUPPORTED: return Status::NOT_SUPPORTED;
            case sys::dev::Status::RECIPIENT_IS_SENDER: return Status::RECIPIENT_IS_SENDER;
            default: return Status::NOT_SUPPORTED;
        }
    }

    const char* describe(Status status)
    {
        switch(status)
        {
            case Status::SUCCESS: return "success";
            case Status::INIT_FAILURE: return "cannot initialize the device";
            case Status::INVALID_OPERATION: return "invalid operation";
            case Status::INVALID_PARAMETER: return "invalid parameter";
            case Status::LOCKED: return "locked";
            case Status::NOT_INITIALIZED: return "device not initialized";
            case Status::DEVICE_ERROR: return "device failure";
            case Status::BUSY: return "busy";
            case Status::ALREADY_OPENED: return "already opened";
            case Status::NO_DEVICE: return "no such device";
            case Status::SYSTEM_ERROR: return "system error";
            case Status::NO_ENTRY: return "no such file or directory";
            case Status::NOT_A_DIRECTORY: return "not a directory";
            case Status::ENTRY_EXISTS: return "file exists";
            case Status::IS_A_DIRECTORY: return "is a directory";
            case Status::NO_MEMORY: return "out of memory";
            case Status::IO_ERROR: return "I/O error";
            case Status::END_OF_DIRECTORY: return "end of directory";
            case Status::NOT_EMPTY: return "directory not empty";
            case Status::CROSS_FILESYSTEM: return "different filesystems";
            case Status::NOT_SUPPORTED: return "not supported";
            case Status::RECIPIENT_NOT_FOUND: return "service not available";
            case Status::RECIPIENT_IS_SENDER: return "a port cannot send to itself";
            default: return "unknown error";
        }
    }
}