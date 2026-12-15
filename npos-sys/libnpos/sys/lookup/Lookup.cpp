#include "Lookup.hpp"

#include <libnpos/sys/lookup/Api.hpp>

using namespace npos::kernel;
using namespace npos::sys::lookup;

Lookup::Lookup(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt& messageQueue,
    Registry& registry, Priority priority)
    : ipc::Port(name, stack, messageQueue, priority)
    , registry(registry)
{
}

void Lookup::process()
{
    api::lookupPort = getId();

    for(;;)
    {
        ipc::Message* message = nullptr;
        receive(&message);
        handle(*message);
        respond(message);
    }
}

void Lookup::handle(ipc::Message& message)
{
    switch(message.type)
    {
        case msg::REGISTER_DEVICE:
        case msg::REGISTER_PATH:
            onRegister(static_cast<msg::Register&>(message));
            break;

        case msg::FIND_DEVICE:
        case msg::FIND_PATH:
            onFind(static_cast<msg::Find&>(message));
            break;

        case msg::FIND_NAME:
            onFindName(static_cast<msg::FindName&>(message));
            break;

        default:
            message.output.status = msg::UNKNOWN_REQUEST;
            break;
    }
}

void Lookup::onRegister(msg::Register& request)
{
    // The port comes from the sender, a port can't register a name for another one.
    ipc::Oid oid{request.sender, request.getObject()};
    request.setStatus(registry.add(request.getKind(), request.getName(), oid));
}

void Lookup::onFind(msg::Find& request)
{
    const Registry::Entry* entry = nullptr;
    size_t consumed = 0;

    if(request.getKind() == msg::Kind::DEVICE)
    {
        entry = registry.findDevice(request.getName());
        consumed = request.getName().size();
    }
    else
    {
        entry = registry.findPath(request.getName());

        if(entry != nullptr)
            consumed = Registry::getConsumedLength(*entry);
    }

    if(entry == nullptr)
        request.setStatus(msg::NOT_FOUND);
    else
        request.setFound(entry->oid, consumed).setStatus(msg::SUCCESS);
}

void Lookup::onFindName(msg::FindName& request)
{
    auto* entry = registry.findName(request.getPort());

    if(entry == nullptr)
        return void(request.setStatus(msg::NOT_FOUND));

    if(not request.setName(etl::string_view(entry->name.data(), entry->name.size())))
        return void(request.setStatus(msg::NO_MEMORY));

    request.setStatus(msg::SUCCESS);
}
