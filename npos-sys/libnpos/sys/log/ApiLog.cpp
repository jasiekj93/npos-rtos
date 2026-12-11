/**
 * @file ApiLog.cpp
 * @author Adrian Szczepanski
 * @date 14-10-2026
 */

#include "Api.hpp"

namespace npos::sys::log::api
{
    kernel::ipc::PortId recipient = kernel::ipc::NULL_PORT;

    LogStream syslog(Level level)
    {
        return LogStream(level);
    }
}
