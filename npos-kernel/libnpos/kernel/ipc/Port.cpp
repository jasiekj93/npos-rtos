#include "Port.hpp"

#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/kernel/ipc/SystemBus.hpp>

using namespace npos::kernel;
using namespace npos::kernel::ipc;

static void mapToProcess(void* arg)
{
    static_cast<Port*>(arg)->process();
}

Port::Port(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt& messageQueue, Priority priority)
    : nps::Fiber(name, stack, &mapToProcess, this, priority)
    , messageQueue(messageQueue)
{
}

void Port::send(Message& message, PortId recipient)
{
    if(recipient == this->id and recipient != NULL_PORT)
    {
        message.output.status = Message::RECIPIENT_IS_SENDER;
        return;
    }

    message.sender = id;

    if(SystemBus::send(&message, recipient))
    {
        state = State::BLOCKED;
        nps::Scheduler::yield();
    }
    else
        message.output.status = Message::RECIPIENT_NOT_FOUND;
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

bool Port::tryReceive(Message** message)
{
    if(messageQueue.empty())
        return false;

    *message = messageQueue.front();
    messageQueue.pop();
    return true;
}

void Port::respond(Message* message)
{
    SystemBus::respond(message);
}
