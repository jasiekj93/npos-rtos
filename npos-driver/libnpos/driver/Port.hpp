#pragma once

/**
 * @file Port.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <etl/vector.h>

#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/driver/Handler.hpp>

namespace npos::driver
{
    class Port : public kernel::ipc::Port
    {
    public:
        using HandlerStorageInt = etl::ivector<Handler*>;

        template<size_t N>
        using HandlerStorage = etl::vector<Handler*, N>;

        Port(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt&, HandlerStorageInt&, Priority priority = 0);

        bool add(Handler&);
        void process() override;

    protected:
        void handle(kernel::ipc::Message& message);

    private:
        HandlerStorageInt& handlers;
    };


    template<size_t STACK, size_t MESSAGE_QUEUE, size_t HANDLERS>
    class PortStatic : public Port
    {
    public:
        PortStatic(etl::string_view name, Priority priority = 0)
            : Port(name, stackStorage, messageQueueStorage, handlersStorage, priority)
        {
        }

    private:
        alignas(16) uint32_t stackStorage[STACK];
        MessageQueue<MESSAGE_QUEUE> messageQueueStorage;
        HandlerStorage<HANDLERS> handlersStorage;
    };
}