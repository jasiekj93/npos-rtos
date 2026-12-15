#pragma once

/**
 * @file Service.hpp
 * @author Adrian Szczepanski
 * @date 15-12-2026
 */

#include <etl/string.h>

#include <libnpos/kernel/ipc/Message.hpp>

namespace npos::usr
{
    class Service
    {
    public:
        Service(etl::string_view name);

        bool registerName();

        /**
         * @brief Checks if the handler accepts the given message type. Do not return true for Open and Close messages.
         */
        virtual bool accepts(kernel::ipc::Message::Type) const = 0;

        /**
         * @brief Handle incoming request message of accepted type
         * 
         */
        virtual void onRequest(kernel::ipc::Message&) = 0;

        inline kernel::ipc::Oid getOid() const { return oid; }
        inline void setOid(kernel::ipc::Oid value) { oid = value; }

    private:
        etl::string_view name;
        kernel::ipc::Oid oid = kernel::ipc::NULL_OID;
    };
}