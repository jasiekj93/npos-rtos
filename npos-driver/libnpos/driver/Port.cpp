#include "Port.hpp"

using namespace npos;
using namespace npos::driver;

Port::Port(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt& messageQueue, HandlerStorageInt& handlers, Priority priority)
    : kernel::ipc::Port(name, stack, messageQueue, priority)
    , handlers(handlers)
{
} 

bool Port::add(Handler& handler)
{
    if (handlers.full())
        return false;

    if(handlers.size() == kernel::ipc::NULL_OBJECT - 1)
        return false;

    handlers.push_back(&handler);
    return true;
}

void Port::process()
{
    for (auto i = 0; i < handlers.size(); i++)
    {
        handlers[i]->setOid(kernel::ipc::Oid{getId(), static_cast<kernel::ipc::ObjectId>(i)});

        if(not handlers[i]->registerName())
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
    auto device = message.input.link.target;

    if(device == kernel::ipc::NULL_OID)
    {
        message.output.status = sys::dev::Status::NO_DEVICE;
        return;
    }

    if(device.object >= handlers.size())
    {
        message.output.status = sys::dev::Status::NO_DEVICE;
        return;
    }

    if(message.type == sys::dev::msg::Type::OPEN)
        handlers[device.object]->onOpen(static_cast<sys::dev::msg::Open&>(message));
    else if(message.type == sys::dev::msg::Type::CLOSE)
        handlers[device.object]->onClose(static_cast<sys::dev::msg::Close&>(message));
    else
    {
        if(handlers[device.object]->accepts(message.type))
            handlers[device.object]->onRequest(message);
        else
            message.output.status = sys::dev::Status::NOT_SUPPORTED;
    }


}