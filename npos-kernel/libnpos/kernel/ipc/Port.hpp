#pragma once

/**
 * @file Port.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/queue.h>

#include <libnpos/kernel/nps/Fiber.hpp>
#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/kernel/ipc/Bus.hpp>

namespace npos::kernel::ipc
{
    class Port : public nps::Fiber
    {
    public:
        using MessageQueueInt = etl::iqueue<Message*>;

        template <size_t N>
        using MessageQueue = etl::queue<Message*, N>;

        Port(etl::string_view name, etl::span<uint32_t> stack, Priority priority = 0,
            MessageQueueInt&, Bus& bus);        

        virtual void process() = 0;

        inline auto getId() const { return id; }
        inline void setId(PortId newId) { id = newId; }

    protected:
        void send(Message* message, PortId recipient);
        void receive(Message** message);
        void respond(Message* message);
        
    private:
        friend class SystemBus;

        MessageQueueInt& messageQueue;
        PortId id;
        Bus& bus;
        bool receiving = false;
    };

    template<size_t STACK, size_t MESSAGE_QUEUE>
    class PortStatic : public Port
    {
    public:
        PortStatic(etl::string_view name, Priority priority = 0, Bus& bus)
            : Port(name, etl::span<uint32_t>(stack, STACK), priority, messageQueueStatic, bus)
        {
        }
        
    private:
        MessageQueue<MESSAGE_QUEUE> messageQueueStatic;
        alignas(16) uint32_t stack[STACK];
    };

}