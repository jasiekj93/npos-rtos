#pragma once

/**
 * @file Api.hpp
 * @author Adrian Szczepanski
 * @date 14-10-2026
 */

#include <libnpos/sys/log/LogStream.hpp>

namespace npos::sys::log::api
{
    // Address of the service that collects the logs (e.g. a terminal), it sets the address when it is initialized.
    extern kernel::ipc::PortId recipient;

    LogStream syslog(Level level);
}
