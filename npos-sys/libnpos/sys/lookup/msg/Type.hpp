#pragma once

/**
 * @file Type.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <cstdint>

#include <libnpos/sys/MessageTypes.hpp>

namespace npos::sys::lookup::msg
{
    enum Type : kernel::ipc::Message::Type
    {
        REGISTER_DEVICE = sys::msg::type::LOOKUP,
        REGISTER_PATH,              
        FIND_DEVICE,                
        FIND_PATH,
        FIND_NAME,
    };

    enum class Kind : uint8_t
    {
        DEVICE,
        PATH,
    };
}
