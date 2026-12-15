#pragma once

/**
 * @file Heartbeat.hpp
 * @author Adrian Szczepanski
 * @date 19-10-2026
 */

#include <etl/string_view.h>

#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/sys/dev/Api.hpp>

namespace npos::driver
{
    /**
     * @brief Opens the led device and toggles one of its leds every interval ticks. It is a port, because only a
     * port can talk to the drivers. Nobody sends messages to it, so the queue can be the smallest. Add it to the bus
     * and to the scheduler like any other port, and after the Lookup and the driver port that has the led.
     * It ends when the led can't be opened or a toggle fails.
     */
    class Heartbeat : public kernel::ipc::Port
    {
    public:
        Heartbeat(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt&, etl::string_view ledName,
            unsigned ledId, kernel::Tick interval, Priority priority = 0);

        void process() override;

    private:
        etl::string_view ledName;
        unsigned ledId;
        kernel::Tick interval;
    };

    template<size_t STACK>
    class HeartbeatStatic : public Heartbeat
    {
    public:
        HeartbeatStatic(etl::string_view name, etl::string_view ledName, unsigned ledId, kernel::Tick interval,
            Priority priority = 0)
            : Heartbeat(name, stackStorage, queueStorage, ledName, ledId, interval, priority)
        {
        }

    private:
        alignas(16) uint32_t stackStorage[STACK];
        MessageQueue<1> queueStorage;
    };
}
