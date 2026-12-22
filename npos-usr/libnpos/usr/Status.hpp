#pragma once

#include <libnpos/kernel/ipc/Message.hpp>

namespace npos::usr
{
    enum Status : kernel::ipc::Message::Status
    {
        SUCCESS = 0,

        NOT_SUPPORTED = kernel::ipc::Message::MESSAGE_NOT_SUPPORTED,
        NO_SERVICE = kernel::ipc::Message::RECIPIENT_NOT_FOUND,
        RECIPIENT_IS_SENDER = kernel::ipc::Message::RECIPIENT_IS_SENDER
    };
}