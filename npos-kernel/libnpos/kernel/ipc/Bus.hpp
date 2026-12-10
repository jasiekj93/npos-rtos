#pragma once

/**
 * @file Bus.hpp
 * @author Adrian Szczepanski
 * @date 25-09-2026
 */

#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/kernel/nps/Fiber.hpp>

namespace npos::kernel::ipc
{
    class Bus
    {
    public:
        virtual ~Bus() = default;

        virtual bool send(Message*, PortId recipient) = 0;
        virtual void respond(Message*) = 0;
    };
}