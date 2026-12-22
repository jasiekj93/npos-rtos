#pragma once

/**
 * @file Status.hpp
 * @author Adrian Szczepanski
 * @date 11-12-2026
 */

#include <libnpos/kernel/ipc/Message.hpp>

namespace npos::sys::dev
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
        NOT_SUPPORTED = kernel::ipc::Message::MESSAGE_NOT_SUPPORTED,
        RECIPIENT_IS_SENDER = kernel::ipc::Message::RECIPIENT_IS_SENDER
    };
}