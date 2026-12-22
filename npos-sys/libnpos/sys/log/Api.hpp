#pragma once

/**
 * @file Api.hpp
 * @author Adrian Szczepanski
 * @date 14-10-2026
 */

#include <libnpos/sys/log/LogStream.hpp>

namespace npos::sys::log
{
    // Address of the service that collects the logs (e.g. a terminal), it sets the address when it is initialized.
    extern kernel::ipc::PortId recipient;

    LogStream write(Level level);

    inline LogStream debug() { return write(Level::DEBUG); }
    inline LogStream info() { return write(Level::INFO); }
    inline LogStream warning() { return write(Level::WARNING); }
    inline LogStream error() { return write(Level::ERROR); }
}
