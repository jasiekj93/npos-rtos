#pragma once

/**
 * @file Read.hpp
 * @author Adrian Szczepanski
 * @date 11-12-2026
 */

#include <etl/string_view.h>

#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/sys/fs/msg/Type.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::sys::fs::msg::file
{
    struct Read : kernel::ipc::Message
    {
        Read(File& file, etl::span<uint8_t> buffer, size_t maxLength)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::FILE_READ;
            this->input.link.target = file;
            this->input.readWrite.length = maxLength;
            this->output.data = buffer.data();
            this->output.size = buffer.size();
        }

        inline File getFile() const
        {
            return this->input.link.target;
        }

        inline size_t getInputLength() const
        {
            return this->input.readWrite.length;
        }

        inline etl::span<uint8_t> getBuffer() const
        {
            return etl::span<uint8_t>{this->output.data, this->output.size};
        }

        inline size_t getOutputLength() const
        {
            return this->output.readWrite.length;
        }

        inline Read& setOutputLength(size_t length)
        {
            this->output.readWrite.length = length;
            return *this;
        }

        inline fs::Status getStatus() const
        {
            return static_cast<fs::Status>(this->output.status);
        }

        inline Read& setStatus(fs::Status status)
        {
            this->output.status = static_cast<kernel::ipc::Message::Status>(status);
            return *this;
        }
    };

    static_assert(sizeof(Read) == sizeof(kernel::ipc::Message));
}