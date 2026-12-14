#pragma once

/**
 * @file Flags.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <libnpos/kernel/ipc/Message.hpp>

namespace npos::sys::fs
{
    using Flags = unsigned;

    enum Flag : kernel::ipc::Message::Input::Open::Flags
    {
        READ_ONLY = 0x01,
        WRITE_ONLY = 0x02,
        READ_WRITE = 0x03,
        CREATE = 0x0100,
        EXCLUSIVE = 0x0200,
        TRUNCATE = 0x0400,
        APPEND = 0x0800,
    };
}