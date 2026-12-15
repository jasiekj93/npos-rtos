#include "Api.hpp"

#include <libnpos/kernel/ipc/SystemBus.hpp>
#include <libnpos/sys/lookup/Api.hpp>

#include <libnpos/sys/fs/msg/file/Open.hpp>
#include <libnpos/sys/fs/msg/file/Close.hpp>
#include <libnpos/sys/fs/msg/file/Read.hpp>
#include <libnpos/sys/fs/msg/file/Write.hpp>
#include <libnpos/sys/fs/msg/file/Remove.hpp>

#include <libnpos/sys/fs/msg/dir/Close.hpp>
#include <libnpos/sys/fs/msg/dir/Make.hpp>
#include <libnpos/sys/fs/msg/dir/Open.hpp>
#include <libnpos/sys/fs/msg/dir/Read.hpp>
#include <libnpos/sys/fs/msg/dir/Remove.hpp>
#include <libnpos/sys/fs/msg/Rename.hpp>

namespace npos::sys::fs
{
    namespace file
    {
        Status open(File& file, etl::string_view path, Flags flags, size_t* size)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            kernel::ipc::Oid filesystem = kernel::ipc::NULL_OID;
            if(lookup::api::findPath(path, filesystem) != lookup::msg::SUCCESS)
                return Status::NO_ENTRY;

            msg::file::Open message(path, flags);
            port->send(message, filesystem.port);

            auto status = message.getStatus();

            if(status == Status::SUCCESS)
            {
                file = message.getFile();

                if(size != nullptr)
                    *size = message.getSize();
            }

            return status;
        }

        Status close(File& file)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::file::Close message(file);
            port->send(message, file.port);

            auto status = message.getStatus();

            if(status == Status::SUCCESS)
                file = kernel::ipc::NULL_OID;

            return status;
        }

        Status remove(etl::string_view path)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            kernel::ipc::Oid filesystem = kernel::ipc::NULL_OID;

            if(lookup::api::findPath(path, filesystem) != lookup::msg::SUCCESS)
                return Status::NO_ENTRY;

            msg::file::Remove message(path);
            port->send(message, filesystem.port);

            return message.getStatus();
        }

        Status read(File& file, etl::span<uint8_t> buffer, size_t maxLength, size_t& bytesRead)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::file::Read message(file, buffer, maxLength);
            port->send(message, file.port);

            bytesRead = message.getOutputLength();
            return message.getStatus();
        }

        Status write(File& file, etl::span<const uint8_t> buffer)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::file::Write message(file, buffer);
            port->send(message, file.port);

            return message.getStatus();
        }
    }

    namespace dir
    {
        Status open(Dir& dir, etl::string_view path)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            kernel::ipc::Oid filesystem = kernel::ipc::NULL_OID;
            if(lookup::api::findPath(path, filesystem) != lookup::msg::SUCCESS)
                return Status::NO_ENTRY;

            msg::dir::Open message(path);
            port->send(message, filesystem.port);

            auto status = message.getStatus();

            if(status == Status::SUCCESS)
                dir = message.getDir();

            return status;
        }

        Status close(Dir& dir)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::dir::Close message(dir);
            port->send(message, dir.port);

            auto status = message.getStatus();

            if(status == Status::SUCCESS)
                dir = kernel::ipc::NULL_OID;

            return status;
        }

        Status read(Dir& dir, Info& info)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            msg::dir::Read message(dir, info);
            port->send(message, dir.port);

            return message.getStatus();
        }

        Status make(etl::string_view path)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            kernel::ipc::Oid filesystem = kernel::ipc::NULL_OID;
            if(lookup::api::findPath(path, filesystem) != lookup::msg::SUCCESS)
                return Status::NO_ENTRY;

            msg::dir::Make message(path);
            port->send(message, filesystem.port);

            return message.getStatus();
        }

        Status remove(etl::string_view path)
        {
            auto* port = kernel::ipc::SystemBus::getCurrentPort();

            if(port == nullptr)
                return Status::SYSTEM_ERROR;

            kernel::ipc::Oid filesystem = kernel::ipc::NULL_OID;
            if(lookup::api::findPath(path, filesystem) != lookup::msg::SUCCESS)
                return Status::NO_ENTRY;

            msg::dir::Remove message(path);
            port->send(message, filesystem.port);

            return message.getStatus();
        }
    }

    Status rename(etl::string_view oldPath, etl::string_view newPath)
    {
        auto* port = kernel::ipc::SystemBus::getCurrentPort();

        if(port == nullptr)
            return Status::SYSTEM_ERROR;

        if(oldPath.size() > MAX_PATH_LENGTH or newPath.size() > MAX_PATH_LENGTH)
            return Status::INVALID_PARAMETER;

        kernel::ipc::Oid oldFilesystem = kernel::ipc::NULL_OID;
        kernel::ipc::Oid newFilesystem = kernel::ipc::NULL_OID;

        if(lookup::api::findPath(oldPath, oldFilesystem) != lookup::msg::SUCCESS
            or lookup::api::findPath(newPath, newFilesystem) != lookup::msg::SUCCESS)
        {
            return Status::NO_ENTRY;
        }

        if(oldFilesystem.port != newFilesystem.port)
            return Status::CROSS_FILESYSTEM;

        // The message carries one pointer, so the paths go one after the other.
        etl::string<2 * MAX_PATH_LENGTH> paths;
        paths.append(oldPath.data(), oldPath.size());
        paths.append(newPath.data(), newPath.size());

        msg::Rename message(etl::string_view(paths.c_str(), paths.size()), oldPath.size());
        port->send(message, oldFilesystem.port);

        return message.getStatus();
    }
}
