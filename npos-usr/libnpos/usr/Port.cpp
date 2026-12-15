#include "Port.hpp"

#include <libnpos/usr/Status.hpp>

using namespace npos;
using namespace npos::usr;

Port::Port(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt& messageQueue, ServiceStorageInt& services, Priority priority)
    : kernel::ipc::Port(name, stack, messageQueue, priority)
    , services(services)
{
} 

bool Port::add(Service& service)
{
    if (services.full())
        return false;

    if(services.size() == kernel::ipc::NULL_OBJECT - 1)
        return false;

    services.push_back(&service);
    return true;
}

void Port::process()
{
    for (auto i = 0; i < services.size(); i++)
    {
        services[i]->setOid(kernel::ipc::Oid{getId(), static_cast<kernel::ipc::ObjectId>(i)});

        if(not services[i]->registerName())
            return;
    }

    for(;;)
    {
        kernel::ipc::Message* message = nullptr;

        receive(&message);
        handle(*message);
        respond(message);
    }
}

void Port::handle(kernel::ipc::Message& message)
{
    auto service = message.input.link.target;

    if(service == kernel::ipc::NULL_OID)
    {
        message.output.status = usr::Status::NO_SERVICE;
        return;
    }

    if(service.object >= services.size())
    {
        message.output.status = usr::Status::NO_SERVICE;
        return;
    }

    if(services[service.object]->accepts(message.type))
        services[service.object]->onRequest(message);
    else
        message.output.status = usr::Status::NOT_SUPPORTED;
}