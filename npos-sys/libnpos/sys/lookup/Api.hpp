#pragma once

/**
 * @file Api.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/string_view.h>

#include <libnpos/kernel/ipc/Oid.hpp>
#include <libnpos/sys/lookup/msg/Status.hpp>

namespace npos::sys::lookup::api
{
    // Port of the Lookup. The Lookup sets it when it starts, until then it is NULL_PORT and the functions
    // return LOOKUP_UNAVAILABLE. So the Lookup needs the highest priority: it has to run before the ports that register.
    extern kernel::ipc::PortId lookupPort;

    // The functions send a message to the Lookup and wait for the response, so they can be called only from
    // process() of a port (or the functions called from it), otherwise they return CALLER_NOT_A_PORT.

    // Registers the calling port under a device name. The object tells apart the devices of one port.
    msg::Status registerDevice(etl::string_view name, kernel::ipc::ObjectId object = kernel::ipc::NULL_OBJECT);

    // Registers the calling port as the filesystem mounted under the path ("/", "/ram").
    msg::Status registerPath(etl::string_view path);

    msg::Status findDevice(etl::string_view name, kernel::ipc::Oid& oid);

    // Finds the filesystem mounted under the longest path that covers the path ("/" covers every absolute path).
    msg::Status findPath(etl::string_view path, kernel::ipc::Oid& oid);
}
