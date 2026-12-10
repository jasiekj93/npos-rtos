#pragma once

#include <cstdint>

namespace npos::kernel::ipc
{
    using PortId = uint8_t;
    using ObjectId = uint8_t;

    struct Oid
    {
        PortId port;
        ObjectId object;
    };

    static constexpr PortId NULL_PORT = 255;
    static constexpr ObjectId NULL_OBJECT = 255;

    static constexpr Oid NULL_OID = {NULL_PORT, NULL_OBJECT};

    inline bool operator==(const Oid& lhs, const Oid& rhs)
    {
        return lhs.port == rhs.port and lhs.object == rhs.object;
    }

    inline bool operator!=(const Oid& lhs, const Oid& rhs)
    {
        return !(lhs == rhs);
    }
}