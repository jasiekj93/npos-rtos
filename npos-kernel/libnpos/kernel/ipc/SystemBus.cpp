#include "SystemBus.hpp"

using namespace npos::kernel;
using namespace npos::kernel::ipc;

SystemBus::SystemBus(PortStorageInt& ports, PortId startId)
    : ports(ports)
    , startId(startId)
{
}

bool SystemBus::add(Port& port)
{
    if(ports.full())
        return false;

    assignPortId(port);
    ports.push_back(&port);
    return true;
}

bool SystemBus::send(Message *message, PortId recipient)
{
    Port* port = findPort(recipient);

    if(port == nullptr)
        return false;

    if(port->messageQueue.full())
    {
        if(portQueueFullCallback)
            portQueueFullCallback(*port);
        return false;
    }

    port->messageQueue.push(message);

    if(port->state == Port::State::BLOCKED and port->receiving)
        port->state = Port::State::READY;

    return true;
}

void SystemBus::respond(Message* message)
{
    Port* port = findPort(message->sender);

    if(port != nullptr)
    {
        if(port->state == Port::State::BLOCKED and not port->receiving)
            port->state = Port::State::READY;
    }
}