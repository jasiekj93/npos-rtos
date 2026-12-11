#include "Port.hpp"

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
            case LFS_ERR_NOENT:
            case LFS_ERR_NOTDIR: return NO_ENTRY;
            case LFS_ERR_EXIST: return ENTRY_EXISTS;
            case LFS_ERR_ISDIR: return IS_A_DIRECTORY;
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
    hal::ICache* icache, etl::string_view mountPath, etl::span<File> files, Priority priority)
    : ipc::Port(name, stack, messageQueue, priority)
    , flash(flash)
    , icache(icache)
    , mountPath(mountPath)
    , files(files)
{
    for(auto& file : this->files)
    {
        file.config = lfs_file_config{};
        file.config.buffer = file.buffer;
        file.owner = ipc::NULL_PORT;
    }
}

void Port::process()
{
    mount();

    // The filesystem works also when the registration fails: the clients that know the port can send to it.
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
    switch(message.type)
    {
        case sys::fs::msg::FILE_OPEN:
            if(mounted)
                onFileOpen(static_cast<sys::fs::msg::file::Open&>(message));
            else
                message.output.status = sys::fs::IO_ERROR;
            break;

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

        auto result = lfs_file_opencfg(&filesystem, &file.handle, path.c_str(), toLfs(request.getFlags()), &file.config);

        if(result == LFS_ERR_OK)
        {
            file.owner = request.sender;
            request.setFile({getId(), static_cast<ipc::ObjectId>(i)});

            auto size = lfs_file_size(&filesystem, &file.handle);
            request.output.open.size = size < 0 ? 0 : static_cast<size_t>(size);
        }

        return void(request.setStatus(fromLfs(result)));
    }

    request.setStatus(sys::fs::NO_MEMORY);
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
