#include "Service.hpp"

#include <libnpos/sys/lookup/Api.hpp>

using namespace npos;
using namespace npos::usr;

Service::Service(etl::string_view name)
    : name(name)
{
}

bool Service::registerName()
{
    if(oid == kernel::ipc::NULL_OID)
        return false;

    auto result = sys::lookup::api::registerDevice(name, oid.object);

    return (result == sys::lookup::msg::Status::SUCCESS);
}