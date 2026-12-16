#pragma once

/**
 * @file Port.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/queue.h>

#include <libnpos/kernel/nps/Fiber.hpp>
#include <libnpos/kernel/ipc/Message.hpp>

namespace npos::kernel::ipc
{
    class Port : public nps::Fiber
    {
    public:
        using MessageQueueInt = etl::iqueue<Message*>;

        template <size_t N>
        using MessageQueue = etl::queue<Message*, N>;

        Port(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt&, Priority priority = 0);

        virtual void process() = 0;

        inline auto getId() const { return id; }
        inline void setId(PortId newId) { id = newId; }

        inline size_t getQueueSize() const { return messageQueue.size(); }
        inline size_t getQueueCapacity() const { return messageQueue.max_size(); }
#ifdef NPOS_KERNEL_STATS
        // The most messages that waited in the queue at once.
        inline size_t getQueuePeak() const { return queuePeak; }
#endif

        // Blocking calls, they have to be called from the fiber of this port (process() or the functions it calls).
        void send(Message& message, PortId recipient);
        void receive(Message** message);
        // Does not wait: false when the queue is empty.
        bool tryReceive(Message** message);
        void respond(Message* message);

    private:
        friend class SystemBus;

        MessageQueueInt& messageQueue;
        PortId id = NULL_PORT;
        bool receiving = false;
#ifdef NPOS_KERNEL_STATS
        size_t queuePeak = 0;
#endif
    };

    template<size_t STACK, size_t MESSAGE_QUEUE>
    class PortStatic : public Port
    {
    public:
        PortStatic(etl::string_view name, Priority priority = 0)
            : Port(name, etl::span<uint32_t>(stack, STACK), messageQueueStatic, priority)
        {
        }
        
    private:
        MessageQueue<MESSAGE_QUEUE> messageQueueStatic;
        alignas(16) uint32_t stack[STACK];
    };

}