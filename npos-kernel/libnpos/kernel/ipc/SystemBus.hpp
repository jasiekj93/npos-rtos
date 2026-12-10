#pragma once

/**
 * @file SystemBus.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/vector.h>

#include <libnpos/kernel/ipc/Bus.hpp>
#include <libnpos/kernel/ipc/Port.hpp>

namespace npos::kernel::ipc
{
    class SystemBus : public Bus
    {
    public:
        using PortQueueFullCallback = void(*)(Port&);

        using PortStorageInt = etl::ivector<Port*>;

        template<size_t N>
        using PortStorage = etl::vector<Port*, N>;

        SystemBus(PortStorageInt&, PortId startId);

        bool add(Port&);

        bool send(Message*, PortId recipient) override;
        void respond(Message*) override;

        inline void setPortFullCallback(PortQueueFullCallback callback)
        {
            portQueueFullCallback = callback;
        }

    protected:
        Port* findPort(PortId);
        void assignPortId(Port&);

    private:
        PortStorageInt& ports;
        PortId startId;
        PortQueueFullCallback portQueueFullCallback = nullptr;
    };
}