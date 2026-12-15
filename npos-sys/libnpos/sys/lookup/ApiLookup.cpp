#include "Api.hpp"

#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/sys/lookup/msg/Register.hpp>
#include <libnpos/sys/lookup/msg/Find.hpp>
#include <libnpos/sys/lookup/msg/FindName.hpp>
#include <libnpos/sys/Path.hpp>

namespace npos::sys::lookup::api
{
    kernel::ipc::PortId lookupPort = kernel::ipc::NULL_PORT;

    namespace
    {
        msg::Status call(kernel::ipc::Message& message)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return msg::CALLER_NOT_A_PORT;

            // The Lookup would wait for itself.
            if(port->getId() == lookupPort)
                return msg::LOOKUP_UNAVAILABLE;

            port->send(message, lookupPort);
            return static_cast<msg::Status>(message.output.status);
        }
    }

    msg::Status registerDevice(etl::string_view name, kernel::ipc::ObjectId object)
    {
        msg::Register message(msg::Kind::DEVICE, name, object);
        return call(message);
    }

    msg::Status registerPath(etl::string_view path)
    {
        msg::Register message(msg::Kind::PATH, path);
        return call(message);
    }

    msg::Status findDevice(etl::string_view name, kernel::ipc::Oid& oid)
    {
        msg::Find message(msg::Kind::DEVICE, name);
        auto status = call(message);

        if(status == msg::SUCCESS)
            oid = message.getFound();

        return status;
    }

    msg::Status findPath(etl::string_view path, kernel::ipc::Oid& oid)
    {
        msg::Find message(msg::Kind::PATH, path);
        auto status = call(message);

        if(status == msg::SUCCESS)
            oid = message.getFound();

        return status;
    }

    msg::Status findName(kernel::ipc::PortId port, etl::istring& name)
    {
        char buffer[MAX_PATH_LENGTH];
        msg::FindName message(port, etl::span<char>(buffer, sizeof(buffer)));
        auto status = call(message);

        if(status == msg::SUCCESS)
        {
            auto found = message.getName();

            if(found.size() > name.max_size())
                return msg::NO_MEMORY;

            name.assign(found.data(), found.size());
        }

        return status;
    }
}
