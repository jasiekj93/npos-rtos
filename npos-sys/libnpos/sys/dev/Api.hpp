#pragma once

/**
 * @file Api.hpp
 * @author Adrian Szczepanski
 * @date 29-09-2026
 */

#include <etl/span.h>
#include <etl/string_view.h>

#include <libnpos/sys/dev/Status.hpp>
#include <libnpos/sys/dev/Timestamp.hpp>
#include <libnpos/sys/dev/Sha.hpp>

namespace npos::sys::dev
{
    using Device = kernel::ipc::Oid;

    Status open(Device&, etl::string_view path);
    Status close(Device&);

    namespace clock
    {
        Status getTime(Device&, Timestamp&);
        Status setTime(Device&, const Timestamp&);
    }

    namespace led
    {
        Status on(Device&, unsigned ledId);
        Status off(Device&, unsigned ledId);
        Status toggle(Device&, unsigned ledId);
    }

    namespace hash
    {
        Status compute(Device&, etl::span<const uint8_t> input, etl::span<uint8_t> output);
        Status accumulate(Device&, etl::span<const uint8_t> input);
        Status accumulateEnd(Device&, etl::span<const uint8_t> input, Sha256& output);
    }

    namespace backup
    {
        Status read(Device&, uint8_t reg, uint32_t& output);
        Status write(Device&, uint8_t reg, uint32_t input);
    }

    namespace transciever
    {
        Status read(Device&, size_t maxLength, etl::span<uint8_t> output, size_t& bytesRead);
        Status write(Device&, etl::span<const uint8_t> input);
    }
}
