#include "Handler.hpp"

#include <libnpos/sys/lookup/Api.hpp>

using namespace npos;
using namespace npos::driver;

Handler::Handler(etl::string_view name)
    : name(name)
{
}

bool Handler::registerName()
{
    if(oid == kernel::ipc::NULL_OID)
        return false;

    auto result = sys::lookup::api::registerDevice(name, oid.object);

    return (result == sys::lookup::msg::Status::SUCCESS);
}

void Handler::onRequest(kernel::ipc::Message& request)
{
    if(owner == kernel::ipc::NULL_PORT)
    {
        request.output.status = sys::dev::Status::NOT_INITIALIZED;
        return;
    }

    if(owner != request.sender)
    {
        request.output.status = sys::dev::Status::LOCKED;
        return;
    }

    process(request);
}

void Handler::onOpen(sys::dev::msg::Open& request)
{
    if(owner == request.sender)
        return void(request.setStatus(sys::dev::Status::ALREADY_OPENED));

    if(owner != kernel::ipc::NULL_PORT)
        return void(request.setStatus(sys::dev::Status::LOCKED));

    if(not initialize())
        return void(request.setStatus(sys::dev::Status::INIT_FAILURE));
    
    owner = request.sender;
    request.setStatus(sys::dev::Status::SUCCESS).setOpened(getOid());
}

void Handler::onClose(sys::dev::msg::Close& request)
{
    if(owner == kernel::ipc::NULL_PORT)
        return void(request.setStatus(sys::dev::Status::NOT_INITIALIZED));

    if(owner != request.sender)
        return void(request.setStatus(sys::dev::Status::LOCKED));

    owner = kernel::ipc::NULL_PORT;
    deinitialize();
    request.setStatus(sys::dev::Status::SUCCESS);
}
