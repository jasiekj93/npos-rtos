#pragma once

/**
 * @file Log.hpp
 * @author Adrian Szczepanski
 * @date 14-10-2026
 */

#include <libnpos/kernel/ipc/Message.hpp>

namespace npos::sys::log
{
    enum Level : kernel::ipc::Message::Input::Attributes::Value
    {
        DEBUG = 0,
        INFO,
        WARNING,
        ERROR,
    };  

    struct Endl {};
    static Endl endl;
}
