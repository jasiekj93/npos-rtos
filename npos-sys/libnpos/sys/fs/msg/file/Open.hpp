#pragma once

/**
 * @file Open.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/string.h>

#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/sys/fs/Flags.hpp>

namespace npos::sys::fs::msg::file
{
    struct Open : kernel::ipc::Message
    {
        Open(etl::string_view name, Flags)
        {
            //TODO
        }
    };
}