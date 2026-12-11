/**
 * @file ApiLog.cpp
 * @author Adrian Szczepanski
 * @date 14-10-2026
 */

#include "Api.hpp"

namespace npos::sys::log
{
    kernel::ipc::PortId recipient = kernel::ipc::NULL_PORT;

    LogStream write(Level level)
    {
        return LogStream(level);
    }
}
