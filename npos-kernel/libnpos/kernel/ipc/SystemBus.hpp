#pragma once

/**
 * @file SystemBus.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/vector.h>

#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/kernel/ipc/Port.hpp>

namespace npos::kernel::ipc
{
    /**
     * @brief Passes pointers to messages between ports.
     *
     * Like the Scheduler, the bus is an object that owns the storage, but the API used by fibers is static and
     * works on the active bus (see makeActive()), so no port has to hold a reference to it.
     */
    class SystemBus
    {
    public:
        using PortQueueFullCallback = void(*)(Port&);

        using PortStorageInt = etl::ivector<Port*>;

        template<size_t N>
        using PortStorage = etl::vector<Port*, N>;

        SystemBus(PortStorageInt&, PortId startId);

        // Gives the port the next free id (startId + index). False when the storage is full or the ids run out.
        bool add(Port&);

        // Makes this bus the one used by send() and respond(). Call it before the scheduler starts.
        void makeActive();

        inline void setPortFullCallback(PortQueueFullCallback callback)
        {
            portQueueFullCallback = callback;
        }

        /**
         * @brief Puts the message in the queue of the recipient and wakes it up when it waits in receive().
         * Sender of the message has to be set by the caller (Port::send does it).
         *
         * @return false when there is no active bus, no such port or its queue is full.
         */
        static bool send(Message*, PortId recipient);

        // Wakes up the sender of the message when it waits for the response.
        static void respond(Message*);

        // The port whose fiber is running now. Null when the running fiber is not a port or the bus is not active.
        static Port* getCurrentPort();

        // The ports of the active bus in the order of their ids. Null when the bus is not active.
        static const PortStorageInt* getPorts();

    protected:
        Port* findPort(PortId);

    private:
        static inline SystemBus* active = nullptr;

        PortStorageInt& ports;
        PortId startId;
        PortQueueFullCallback portQueueFullCallback = nullptr;
    };

    template<size_t N>
    class SystemBusStatic : public SystemBus
    {
    public:
        explicit SystemBusStatic(PortId startId = 0)
            : SystemBus(portsStatic, startId)
        {
        }

    private:
        PortStorage<N> portsStatic;
    };
}
