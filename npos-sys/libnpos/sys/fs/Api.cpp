#include "Api.hpp"

#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/sys/lookup/Api.hpp>
#include <libnpos/sys/fs/msg/file/Open.hpp>

namespace npos::sys::fs
{
    namespace file
    {
        etl::optional<kernel::ipc::Oid> open(etl::string_view name, Flags flags, Status& status)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return etl::nullopt;

            // First message: which filesystem is mounted under the path.
            kernel::ipc::Oid filesystem = kernel::ipc::NULL_OID;

            if(lookup::api::findPath(name, filesystem) != lookup::msg::SUCCESS)
                return etl::nullopt;

            // Second message: straight to the filesystem, with the whole path. The object of the Oid is not
            // used here, the request is addressed to the port.
            msg::file::Open message(name, flags);
            port->send(message, filesystem.port);

            status = message.getStatus();
            if(status != Status::SUCCESS)
                return etl::nullopt;

            return message.getFile();
        }
    }
}
