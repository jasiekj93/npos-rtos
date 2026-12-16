#include "SystemBus.hpp"

#include <libnpos/kernel/nps/Scheduler.hpp>

using namespace npos::kernel;
using namespace npos::kernel::ipc;

SystemBus::SystemBus(PortStorageInt& ports, PortId startId)
    : ports(ports)
    , startId(startId)
{
    makeActive();
}

bool SystemBus::add(Port& port)
{
    size_t id = static_cast<size_t>(startId) + ports.size();

    // NULL_PORT is reserved, so it can't be given to a port.
    if(ports.full() or id >= NULL_PORT)
        return false;

    port.setId(static_cast<PortId>(id));
    ports.push_back(&port);
    return true;
}

void SystemBus::makeActive()
{
    active = this;
}

Port* SystemBus::findPort(PortId id)
{
    if(id < startId)
        return nullptr;

    size_t index = static_cast<size_t>(id) - startId;
    return index < ports.size() ? ports[index] : nullptr;
}

Port* SystemBus::getCurrentPort()
{
    auto* fiber = nps::Scheduler::getCurrentFiber();

    if(active == nullptr or fiber == nullptr)
        return nullptr;

    // Comparing pointers to the base class: no downcast of an arbitrary fiber is needed.
    for(auto* port : active->ports)
    {
        if(static_cast<nps::Fiber*>(port) == fiber)
            return port;
    }

    return nullptr;
}

const SystemBus::PortStorageInt* SystemBus::getPorts()
{
    return active ? &active->ports : nullptr;
}

bool SystemBus::send(Message* message, PortId recipient)
{
    if(active == nullptr)
        return false;

    Port* port = active->findPort(recipient);

    if(port == nullptr)
        return false;

    if(port->messageQueue.full())
    {
        if(active->portQueueFullCallback)
            active->portQueueFullCallback(*port);
        return false;
    }

    port->messageQueue.push(message);
#ifdef NPOS_KERNEL_STATS
    if(port->messageQueue.size() > port->queuePeak)
        port->queuePeak = port->messageQueue.size();
#endif

    // Only a port that waits in receive() is woken up here. One that waits for a response is not.
    if(port->state == Port::State::BLOCKED and port->receiving)
        port->state = Port::State::READY;

    return true;
}

void SystemBus::respond(Message* message)
{
    if(active == nullptr)
        return;

    Port* port = active->findPort(message->sender);

    // A port that waits in receive() is not woken up by a response, there would be no message to take.
    if(port != nullptr and port->state == Port::State::BLOCKED and not port->receiving)
        port->state = Port::State::READY;
}
