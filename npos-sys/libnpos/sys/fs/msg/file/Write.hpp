#pragma once

/**
 * @file Write.hpp
 * @author Adrian Szczepanski
 * @date 11-12-2026
 */

#include <etl/string_view.h>

#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/sys/fs/msg/Type.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::sys::fs::msg::file
{
    struct Write : kernel::ipc::Message
    {
        Write(File& file, etl::span<const uint8_t> buffer)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::FILE_WRITE;
            this->input.link.target = file;
            this->input.data = buffer.data();
            this->input.size = buffer.size();
        }

        inline File getFile() const
        {
            return this->input.link.target;
        }

        inline etl::span<const uint8_t> getBuffer() const
        {
            return etl::span<const uint8_t>{this->input.data, this->input.size};
        }

        inline size_t getOutputLength() const
        {
            return this->output.readWrite.length;
        }

        inline Write& setOutputLength(size_t length)
        {
            this->output.readWrite.length = length;
            return *this;
        }

        inline fs::Status getStatus() const
        {
            return static_cast<fs::Status>(this->output.status);
        }

        inline Write& setStatus(fs::Status status)
        {
            this->output.status = static_cast<kernel::ipc::Message::Status>(status);
            return *this;
        }
    };

    static_assert(sizeof(Write) == sizeof(kernel::ipc::Message));
}