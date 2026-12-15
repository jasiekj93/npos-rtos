#pragma once

/**
 * @file Rename.hpp
 * @author Adrian Szczepanski
 * @date 15-12-2026
 */

#include <etl/string_view.h>

#include <libnpos/kernel/ipc/Message.hpp>
#include <libnpos/sys/fs/msg/Type.hpp>
#include <libnpos/sys/fs/Status.hpp>

namespace npos::sys::fs::msg
{
    /**
     * @brief Request to the filesystem to move a file or a directory to another path of the same filesystem.
     * Both paths are whole paths ("/ram/a" and "/ram/b"), the filesystem takes its mount path off both. The message
     * has room for one pointer, so the paths are one after the other in one buffer of the caller: `paths`, where the
     * first `oldLength` characters are the old path. The buffer has to stay valid until the response.
     */
    struct Rename : kernel::ipc::Message
    {
        Rename(etl::string_view paths, size_t oldLength)
            : kernel::ipc::Message{}
        {
            this->type = msg::Type::RENAME;
            this->input.data = reinterpret_cast<const uint8_t*>(paths.data());
            this->input.size = paths.size();
            this->input.readWrite.length = oldLength;
        }

        inline etl::string_view getOldPath() const
        {
            return etl::string_view(reinterpret_cast<const char*>(this->input.data), getOldLength());
        }

        inline etl::string_view getNewPath() const
        {
            return etl::string_view(reinterpret_cast<const char*>(this->input.data) + getOldLength(),
                this->input.size - getOldLength());
        }

        inline fs::Status getStatus() const
        {
            return static_cast<fs::Status>(this->output.status);
        }

        inline Rename& setStatus(fs::Status status)
        {
            this->output.status = static_cast<kernel::ipc::Message::Status>(status);
            return *this;
        }

    private:
        // A length that does not fit in the buffer is taken as the whole buffer, so the new path is empty then.
        inline size_t getOldLength() const
        {
            return (this->input.readWrite.length < this->input.size) ? this->input.readWrite.length : this->input.size;
        }
    };

    static_assert(sizeof(Rename) == sizeof(kernel::ipc::Message));
}
