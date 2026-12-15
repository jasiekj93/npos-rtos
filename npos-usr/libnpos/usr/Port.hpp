#pragma once

/**
 * @file Port.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <etl/vector.h>

#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/usr/Service.hpp>

namespace npos::usr
{
    class Port : public kernel::ipc::Port
    {
    public:
        using ServiceStorageInt = etl::ivector<Service*>;

        template<size_t N>
        using ServiceStorage = etl::vector<Service*, N>;

        Port(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt&, ServiceStorageInt&, Priority priority = 0);

        bool add(Service&);
        void process() override;

    protected:
        void handle(kernel::ipc::Message& message);

    private:
        ServiceStorageInt& services;
    };


    template<size_t STACK, size_t MESSAGE_QUEUE, size_t SERVICES>
    class PortStatic : public Port
    {
    public:
        PortStatic(etl::string_view name, Priority priority = 0)
            : Port(name, stackStorage, messageQueueStorage, servicesStorage, priority)
        {
        }

    private:
        alignas(16) uint32_t stackStorage[STACK];
        MessageQueue<MESSAGE_QUEUE> messageQueueStorage;
        ServiceStorage<SERVICES> servicesStorage;
    };
}