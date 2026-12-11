#pragma once

/**
 * @file MessageTypes.hpp
 * @author Adrian Szczepanski
 * @date 11-12-2026
 */

#include <libnpos/kernel/ipc/Message.hpp>

namespace npos::sys::msg::type
{
    static constexpr kernel::ipc::Message::Type LOG = 0x0000;
    static constexpr kernel::ipc::Message::Type LOOKUP = 0x0080;
    static constexpr kernel::ipc::Message::Type DEV = 0x0100;
    static constexpr kernel::ipc::Message::Type FS = 0x0200;
    static constexpr kernel::ipc::Message::Type NET = 0x0300;
    static constexpr kernel::ipc::Message::Type USER = 0x0400;
}