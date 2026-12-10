#include "Port.hpp"

#include <libnpos/kernel/nps/Scheduler.hpp>

using namespace npos::kernel;
using namespace npos::kernel::ipc;

static void mapToProcess(void* arg)
{
    static_cast<Port*>(arg)->process();
}

Port::Port(etl::string_view name, etl::span<uint32_t> stack, Priority priority,
    MessageQueueInt& messageQueue, Bus& bus)
    : nps::Fiber(name, stack, &mapToProcess, this, priority)
    , messageQueue(messageQueue)
    , bus(bus)
{
}

void Port::send(Message *message, PortId recipient)
{
    message->sender = id;

    if(bus.send(message, recipient))
    {
        state = State::BLOCKED;
        nps::Scheduler::yield();
    }
    else
        message->output.status = Message::RECIPIENT_NOT_FOUND;
}

void Port::receive(Message** message)
{
    if(not messageQueue.empty())
    {
        *message = messageQueue.front();
        messageQueue.pop();
    }
    else
    {
        receiving = true;
        state = State::BLOCKED;

        nps::Scheduler::yield();

        receiving = false;
        *message = messageQueue.front();
        messageQueue.pop();
    }
}

void Port::respond(Message* message)
{
    bus.respond(message);
}
