#pragma once

/**
 * @file Api.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/string.h>
#include <etl/string_view.h>

#include <libnpos/kernel/ipc/Oid.hpp>
#include <libnpos/sys/lookup/msg/Status.hpp>

namespace npos::sys::lookup::api
{
    /**
     * @brief The port ID of the Lookup service.
     * 
     * This port is set by the Lookup service when it starts. Until then, it is NULL_PORT and the functions
     * return LOOKUP_UNAVAILABLE.
     */
    extern kernel::ipc::PortId lookupPort;

    /**
     * @brief Register a device with the Lookup service.
     * 
     * @param name The name of the device to register.
     * @param object The object ID of the device.
     * @return msg::Status The status of the operation.
     */
    msg::Status registerDevice(etl::string_view name, kernel::ipc::ObjectId object = kernel::ipc::NULL_OBJECT);

    /**
     * @brief Register the calling port as the filesystem mounted under the specified path.
     * 
     * @param path The path to register.
     * @return msg::Status The status of the operation.
     */
    msg::Status registerPath(etl::string_view path);

    /**
     * @brief Find a device by its name.
     * 
     * @param name The name of the device to find.
     * @param oid The object ID of the found device.
     * @return msg::Status The status of the operation.
     */
    msg::Status findDevice(etl::string_view name, kernel::ipc::Oid& oid);

    /**
     * @brief Find the filesystem mounted under the longest path that covers the specified path.
     * 
     * @param path The path to search for.
     * @param oid The object ID of the found filesystem.
     * @return msg::Status The status of the operation.
     */
    msg::Status findPath(etl::string_view path, kernel::ipc::Oid& oid);

    /**
     * @brief Find the name a port registered (a device name before a mount path), e.g. to print who sends a log.
     * 
     * @param port The port ID to find the name for.
     * @param name The string to store the found name.
     * @return msg::Status The status of the operation.
     */
    msg::Status findName(kernel::ipc::PortId port, etl::istring& name);
}
