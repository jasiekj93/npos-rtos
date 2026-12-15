#include "Port.hpp"

#include <cstring>

#include <etl/algorithm.h>

#include <libnpos/sys/lookup/Api.hpp>

using namespace npos::kernel;
using namespace npos::littlefs;

namespace
{
    npos::sys::fs::Status fromLfs(int result)
    {
        using namespace npos::sys::fs;

        switch(result)
        {
            case LFS_ERR_OK: return SUCCESS;
            case LFS_ERR_NOENT: return NO_ENTRY;
            case LFS_ERR_NOTDIR: return NOT_A_DIRECTORY;
            case LFS_ERR_EXIST: return ENTRY_EXISTS;
            case LFS_ERR_ISDIR: return IS_A_DIRECTORY;
            case LFS_ERR_NOTEMPTY: return NOT_EMPTY;
            case LFS_ERR_NOMEM:
            case LFS_ERR_NOSPC: return NO_MEMORY;
            case LFS_ERR_INVAL:
            case LFS_ERR_NAMETOOLONG: return INVALID_PARAMETER;
            default: return IO_ERROR;
        }
    }

    int toLfs(npos::sys::fs::Flags flags)
    {
        using namespace npos::sys::fs;

        int result = 0;

        if((flags & READ_WRITE) == READ_WRITE)
            result = LFS_O_RDWR;
        else if(flags & WRITE_ONLY)
            result = LFS_O_WRONLY;
        else
            result = LFS_O_RDONLY;

        if(flags & CREATE)
            result |= LFS_O_CREAT;
        if(flags & EXCLUSIVE)
            result |= LFS_O_EXCL;
        if(flags & TRUNCATE)
            result |= LFS_O_TRUNC;
        if(flags & APPEND)
            result |= LFS_O_APPEND;

        return result;
    }

    template<typename T>
    T& from(const lfs_config* config)
    {
        return *static_cast<T*>(config->context);
    }
}

Port::Port(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt& messageQueue, hal::Flash& flash,
    hal::ICache* icache, etl::string_view mountPath, etl::span<File> files, etl::span<Dir> dirs, Priority priority)
    : ipc::Port(name, stack, messageQueue, priority)
    , flash(flash)
    , icache(icache)
    , mountPath(mountPath)
    , files(files)
    , dirs(dirs)
{
}

void Port::process()
{
    mount();
    sys::lookup::api::registerPath(mountPath);

    for(;;)
    {
        ipc::Message* message = nullptr;
        receive(&message);
        handle(*message);
        respond(message);
    }
}

bool Port::mount()
{
    // The storage of the slots may be built after this object (PortStatic), so it is touched here, not in the constructor.
    for(auto& file : files)
    {
        file.config = lfs_file_config{};
        file.config.buffer = file.buffer;
        file.owner = ipc::NULL_PORT;
    }

    for(auto& dir : dirs)
        dir.owner = ipc::NULL_PORT;

    // The disk operations are called by littlefs with this pointer.
    config.context = this;
    config.read = [](const lfs_config* c, lfs_block_t block, lfs_off_t offset, void* buffer, lfs_size_t size)
    {
        return from<Port>(c).readDisk(block, offset, buffer, size);
    };
    config.prog = [](const lfs_config* c, lfs_block_t block, lfs_off_t offset, const void* buffer, lfs_size_t size)
    {
        return from<Port>(c).programDisk(block, offset, buffer, size);
    };
    config.erase = [](const lfs_config* c, lfs_block_t block)
    {
        return from<Port>(c).eraseDisk(block);
    };
    config.sync = [](const lfs_config* c)
    {
        return from<Port>(c).syncDisk();
    };

    config.read_size = CACHE_SIZE;
    config.prog_size = flash.getProgramSize();
    config.block_size = flash.getBlockSize();
    config.block_count = flash.getBlockCount();
    config.block_cycles = flash.getBlockCycles();
    config.cache_size = CACHE_SIZE;
    config.lookahead_size = LOOKAHEAD_SIZE;
    config.read_buffer = readBuffer;
    config.prog_buffer = programBuffer;
    config.lookahead_buffer = lookaheadBuffer;

    if(icache != nullptr)
        icache->init();

    mounted = lfs_mount(&filesystem, &config) >= 0;

    if(not mounted and lfs_format(&filesystem, &config) >= 0)
        mounted = lfs_mount(&filesystem, &config) >= 0;

    return mounted;
}

void Port::handle(ipc::Message& message)
{
    if(not mounted)
    {
        message.output.status = sys::fs::IO_ERROR;
        return;
    }

    switch(message.type)
    {
        case sys::fs::msg::FILE_OPEN:
            return onFileOpen(static_cast<sys::fs::msg::file::Open&>(message));
        case sys::fs::msg::FILE_CLOSE:
            return onFileClose(static_cast<sys::fs::msg::file::Close&>(message));
        case sys::fs::msg::FILE_READ:
            return onFileRead(static_cast<sys::fs::msg::file::Read&>(message));
        case sys::fs::msg::FILE_WRITE:
            return onFileWrite(static_cast<sys::fs::msg::file::Write&>(message));
        case sys::fs::msg::FILE_REMOVE:
            return onFileRemove(static_cast<sys::fs::msg::file::Remove&>(message));
        case sys::fs::msg::DIR_OPEN:
            return onDirOpen(static_cast<sys::fs::msg::dir::Open&>(message));
        case sys::fs::msg::DIR_CLOSE:
            return onDirClose(static_cast<sys::fs::msg::dir::Close&>(message));
        case sys::fs::msg::DIR_READ:
            return onDirRead(static_cast<sys::fs::msg::dir::Read&>(message));
        case sys::fs::msg::DIR_MAKE:
            return onDirMake(static_cast<sys::fs::msg::dir::Make&>(message));
        case sys::fs::msg::DIR_REMOVE:
            return onDirRemove(static_cast<sys::fs::msg::dir::Remove&>(message));
        case sys::fs::msg::RENAME:
            return onRename(static_cast<sys::fs::msg::Rename&>(message));
        default:
            message.output.status = ipc::Message::MESSAGE_NOT_SUPPORTED;
            break;
    }
}

void Port::onFileOpen(sys::fs::msg::file::Open& request)
{
    sys::Path path;
    auto status = toLocalPath(request.getPath(), path);

    if(status != sys::fs::SUCCESS)
        return void(request.setStatus(status));

    for(size_t i = 0; i < files.size(); ++i)
    {
        auto& file = files[i];

        if(file.owner != ipc::NULL_PORT)
            continue;

        auto flags = toLfs(request.getFlags());
        auto result = lfs_file_opencfg(&filesystem, &file.handle, path.c_str(), flags, &file.config);

        if(result == LFS_ERR_OK)
        {
            file.owner = request.sender;
            file.access = flags & LFS_O_RDWR;
            request.setFile({getId(), static_cast<ipc::ObjectId>(i)});

            auto size = lfs_file_size(&filesystem, &file.handle);
            request.output.open.size = size < 0 ? 0 : static_cast<size_t>(size);
        }

        return void(request.setStatus(fromLfs(result)));
    }

    request.setStatus(sys::fs::NO_MEMORY);
}

void Port::onFileClose(sys::fs::msg::file::Close& request)
{
    auto oid = request.getFile();

    if(not checkFileOid(oid, request))
        return;

    auto result = lfs_file_close(&filesystem, &files[oid.object].handle);
    files[oid.object].owner = ipc::NULL_PORT;

    return void(request.setStatus(fromLfs(result)));
}

void Port::onFileRead(sys::fs::msg::file::Read& request)
{
    auto oid = request.getFile();

    if(not checkFileOid(oid, request))
        return;

    if((files[oid.object].access & LFS_O_RDONLY) == 0)
    {
        request.setOutputLength(0);
        return void(request.setStatus(sys::fs::INVALID_PARAMETER));
    }

    auto buffer = request.getBuffer();
    // The buffer is the limit, whatever length the caller asked for.
    auto length = etl::min(request.getInputLength(), buffer.size());
    auto result = lfs_file_read(&filesystem, &files[oid.object].handle, buffer.data(), length);

    if(result >= 0)
    {
        request.setOutputLength(static_cast<size_t>(result));
        request.setStatus(sys::fs::SUCCESS);
    }
    else
    {
        request.setOutputLength(0);
        request.setStatus(fromLfs(result));
    }
}

void Port::onFileWrite(sys::fs::msg::file::Write& request)
{
    auto oid = request.getFile();

    if(not checkFileOid(oid, request))
        return;

    if((files[oid.object].access & LFS_O_WRONLY) == 0)
    {
        request.setOutputLength(0);
        return void(request.setStatus(sys::fs::INVALID_PARAMETER));
    }

    auto buffer = request.getBuffer();
    auto result = lfs_file_write(&filesystem, &files[oid.object].handle, buffer.data(), buffer.size());

    if(result >= 0)
    {
        request.setOutputLength(static_cast<size_t>(result));
        request.setStatus(sys::fs::SUCCESS);
    }
    else
    {
        request.setOutputLength(0);
        request.setStatus(fromLfs(result));
    }
}

void Port::onFileRemove(sys::fs::msg::file::Remove& request)
{
    request.setStatus(remove(request.getPath(), LFS_TYPE_REG));
}

void Port::onDirOpen(sys::fs::msg::dir::Open& request)
{
    sys::Path path;
    auto status = toLocalPath(request.getPath(), path);

    if(status != sys::fs::SUCCESS)
        return void(request.setStatus(status));

    for(size_t i = 0; i < dirs.size(); ++i)
    {
        auto& dir = dirs[i];

        if(dir.owner != ipc::NULL_PORT)
            continue;

        auto result = lfs_dir_open(&filesystem, &dir.handle, path.c_str());

        if(result == LFS_ERR_OK)
        {
            dir.owner = request.sender;
            request.setDir({getId(), static_cast<ipc::ObjectId>(i)});
        }

        return void(request.setStatus(fromLfs(result)));
    }

    request.setStatus(sys::fs::NO_MEMORY);
}

void Port::onDirClose(sys::fs::msg::dir::Close& request)
{
    auto oid = request.getDir();

    if(not checkDirOid(oid, request))
        return;

    auto& dir = dirs[oid.object];
    auto result = lfs_dir_close(&filesystem, &dir.handle);

    // littlefs forgets the directory even when closing fails, so the slot is free anyway.
    dir.owner = ipc::NULL_PORT;

    request.setStatus(fromLfs(result));
}

void Port::onDirRead(sys::fs::msg::dir::Read& request)
{
    auto oid = request.getDir();

    if(not checkDirOid(oid, request))
        return;

    auto& dir = dirs[oid.object];
    lfs_info entry;
    int result;

    // "." and ".." are not reported.
    do
    {
        result = lfs_dir_read(&filesystem, &dir.handle, &entry);
    }
    while(result > 0 and (std::strcmp(entry.name, ".") == 0 or std::strcmp(entry.name, "..") == 0));

    if(result < 0)
        return void(request.setStatus(fromLfs(result)));

    // 0 means there are no more entries.
    if(result == 0)
        return void(request.setStatus(sys::fs::END_OF_DIRECTORY));

    auto& info = request.getEntry();
    info.path.assign(entry.name);
    info.size = entry.size;
    info.type = (entry.type == LFS_TYPE_DIR ? sys::fs::Info::Type::DIRECTORY : sys::fs::Info::Type::FILE);

    request.setStatus(sys::fs::SUCCESS);
}

void Port::onDirMake(sys::fs::msg::dir::Make& request)
{
    sys::Path path;
    auto status = toLocalPath(request.getPath(), path);

    if(status != sys::fs::SUCCESS)
        return void(request.setStatus(status));

    auto result = lfs_mkdir(&filesystem, path.c_str());
    request.setStatus(fromLfs(result));
}

void Port::onDirRemove(sys::fs::msg::dir::Remove& request)
{
    request.setStatus(remove(request.getPath(), LFS_TYPE_DIR));
}

void Port::onRename(sys::fs::msg::Rename& request)
{
    sys::Path oldPath;
    sys::Path newPath;
    auto status = toLocalPath(request.getOldPath(), oldPath);

    if(status == sys::fs::SUCCESS)
        status = toLocalPath(request.getNewPath(), newPath);

    if(status != sys::fs::SUCCESS)
        return void(request.setStatus(status));

    auto oldView = etl::string_view(oldPath.c_str(), oldPath.size());
    auto newView = etl::string_view(newPath.c_str(), newPath.size());

    // The root can't be moved, and nothing can be moved into itself: "/a" to "/a/b".
    if(oldView == "/" or (newView.size() > oldView.size() and newView.compare(0, oldView.size(), oldView) == 0
        and newView[oldView.size()] == '/'))
    {
        return void(request.setStatus(sys::fs::INVALID_PARAMETER));
    }

    lfs_info info;
    auto result = lfs_stat(&filesystem, oldPath.c_str(), &info);

    if(result != LFS_ERR_OK)
        return void(request.setStatus(fromLfs(result)));

    // lfs_rename replaces what is there, here an entry that exists is an error. It is also the case of a path moved to itself.
    result = lfs_stat(&filesystem, newPath.c_str(), &info);

    if(result == LFS_ERR_OK)
        return void(request.setStatus(sys::fs::ENTRY_EXISTS));

    if(result != LFS_ERR_NOENT)
        return void(request.setStatus(fromLfs(result)));

    request.setStatus(fromLfs(lfs_rename(&filesystem, oldPath.c_str(), newPath.c_str())));
}

bool Port::checkFileOid(sys::fs::File oid, kernel::ipc::Message& request)
{
    if(oid.port != getId())
    {
        request.output.status = sys::fs::INVALID_PARAMETER;
        return false;
    }

    if(oid.object >= files.size())
    {
        request.output.status = sys::fs::INVALID_PARAMETER;
        return false;
    }

    if(files[oid.object].owner == ipc::NULL_PORT)
    {
        request.output.status = sys::fs::INVALID_PARAMETER;
        return false;
    }

    if(files[oid.object].owner != request.sender)
    {
        request.output.status = sys::fs::LOCKED;
        return false;
    }

    return true;
}

bool Port::checkDirOid(sys::fs::Dir oid, kernel::ipc::Message& request)
{
    if(oid.port != getId())
    {
        request.output.status = sys::fs::INVALID_PARAMETER;
        return false;
    }

    if(oid.object >= dirs.size())
    {
        request.output.status = sys::fs::INVALID_PARAMETER;
        return false;
    }

    if(dirs[oid.object].owner == ipc::NULL_PORT)
    {
        request.output.status = sys::fs::INVALID_PARAMETER;
        return false;
    }

    if(dirs[oid.object].owner != request.sender)
    {
        request.output.status = sys::fs::LOCKED;
        return false;
    }

    return true;
}

npos::sys::fs::Status Port::remove(etl::string_view path, uint8_t expectedType)
{
    sys::Path local;
    auto status = toLocalPath(path, local);

    if(status != sys::fs::SUCCESS)
        return status;

    lfs_info info;
    auto result = lfs_stat(&filesystem, local.c_str(), &info);

    if(result == LFS_ERR_OK)
    {
        if(info.type != expectedType)
            return expectedType == LFS_TYPE_DIR ? sys::fs::NOT_A_DIRECTORY : sys::fs::IS_A_DIRECTORY;

        result = lfs_remove(&filesystem, local.c_str());
    }

    return fromLfs(result);
}

npos::sys::fs::Status Port::toLocalPath(etl::string_view path, sys::Path& local) const
{
    if(mountPath != "/")
    {
        auto isInside = path.size() >= mountPath.size()
            and path.compare(0, mountPath.size(), mountPath) == 0
            and (path.size() == mountPath.size() or path[mountPath.size()] == '/');

        if(not isInside)
            return sys::fs::NO_ENTRY;

        path.remove_prefix(mountPath.size());
    }

    if(path.empty())
        path = "/";

    if(path.size() > local.max_size())
        return sys::fs::INVALID_PARAMETER;

    local.assign(path.begin(), path.end());
    return sys::fs::SUCCESS;
}

int Port::readDisk(lfs_block_t block, lfs_off_t offset, void* buffer, lfs_size_t size)
{
    auto address = flash.getStartAddress() + block * flash.getBlockSize() + offset;
    return flash.read(address, static_cast<uint8_t*>(buffer), size) ? LFS_ERR_OK : LFS_ERR_IO;
}

int Port::programDisk(lfs_block_t block, lfs_off_t offset, const void* buffer, lfs_size_t size)
{
    auto address = flash.getStartAddress() + block * flash.getBlockSize() + offset;
    auto data = static_cast<const uint8_t*>(buffer);

    if(icache != nullptr and not icache->disable())
        return LFS_ERR_IO;

    if(not flash.unlock())
        return LFS_ERR_IO;

    for(size_t i = 0; i < size; i += flash.getProgramSize())
    {
        if(not flash.waitForLastOperation(0x10000) or not flash.program(address, data))
        {
            flash.lock();
            return LFS_ERR_IO;
        }

        address += flash.getProgramSize();
        data += flash.getProgramSize();
    }

    if(not flash.lock())
        return LFS_ERR_IO;

    if(icache != nullptr and not icache->enable())
        return LFS_ERR_IO;

    return LFS_ERR_OK;
}

int Port::eraseDisk(lfs_block_t block)
{
    if(not flash.unlock())
        return LFS_ERR_IO;

    if(not flash.eraseBlocks(block, 1))
    {
        flash.lock();
        return LFS_ERR_IO;
    }

    return flash.lock() ? LFS_ERR_OK : LFS_ERR_IO;
}

int Port::syncDisk()
{
    if(not flash.waitForLastOperation(0x10000))
    {
        flash.lock();
        return LFS_ERR_IO;
    }

    return LFS_ERR_OK;
}
