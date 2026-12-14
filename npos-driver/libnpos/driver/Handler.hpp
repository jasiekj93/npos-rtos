#pragma once

/**
 * @file Handler.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <etl/string.h>

#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/sys/dev/msg/Open.hpp>
#include <libnpos/sys/dev/msg/Close.hpp>

namespace npos::driver
{
    class Handler
    {
    public:
        Handler(etl::string_view name);

        bool registerName();

        /**
         * @brief Checks if the handler accepts the given message type. Do not return true for Open and Close messages.
         */
        virtual bool accepts(kernel::ipc::Message::Type) const = 0;

        virtual void onRequest(kernel::ipc::Message&);
        virtual void onOpen(sys::dev::msg::Open&);
        virtual void onClose(sys::dev::msg::Close&);

        inline kernel::ipc::Oid getOid() const { return oid; }
        inline void setOid(kernel::ipc::Oid value) { oid = value; }

    protected:
        /**
         * @brief Process message of accepted type
         * 
         */
        virtual void process(kernel::ipc::Message&) = 0;

        /**
         * @brief Initialize hal hardware
         */
        virtual bool initialize() = 0;

        /**
         * @brief Deinitialize hal hardware
         * 
         */
        virtual void deinitialize() = 0;

    private:
        etl::string_view name;
        kernel::ipc::Oid oid = kernel::ipc::NULL_OID;
        kernel::ipc::PortId owner = kernel::ipc::NULL_PORT;
    };
}