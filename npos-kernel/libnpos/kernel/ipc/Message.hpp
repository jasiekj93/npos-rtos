#pragma once

/**
 * @file Message.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <cstddef>

#include <libnpos/kernel/ipc/Oid.hpp>

namespace npos::kernel::ipc
{
    struct Message
    {
        static constexpr size_t RAW_SIZE = 16;

        using Status = uint8_t;
        using Type = uint16_t;

        static constexpr Status RECIPIENT_NOT_FOUND = 255;
        static constexpr Status MESSAGE_NOT_SUPPORTED = 254;
        static constexpr Status RECIPIENT_IS_SENDER = 253;

        struct Input
        {
            struct Open
            {
                using Flags = uint32_t;

                Flags flags;
            };

            struct Attributes
            {
                using Value = uint64_t;
                using Mode = uint8_t;

                Mode mode;
                Value value;
            };

            struct ReadWrite
            {
                using Offset = uint32_t;
                using Length = size_t;
                using Mode = uint8_t;

                Offset offset;
                Length length;
                Mode mode;
            };

            struct Link
            {
                Oid target;
                Attributes attributes;
            };

            union
            {
                Open open;
                Attributes attributes;
                ReadWrite readWrite;
                Link link;

                uint8_t raw[RAW_SIZE];
            };
            

            const uint8_t* data;
            size_t size;
        };

        struct Output
        {
            struct Attributes
            {
                using Value = uint64_t;
                
                Value value;
            };

            struct Open
            {
                Oid opened;
                size_t size;
            };

            struct ReadWrite
            {
                using Length = size_t;

                Length length;
            };

            union
            {
                Attributes attributes;
                Open open;
                ReadWrite readWrite;

                uint8_t raw[RAW_SIZE];
            };

            Status status; 
            uint8_t* data;
            size_t size;
        };

        PortId sender = NULL_PORT;
        Type type;

        Input input;
        Output output;
    };
}