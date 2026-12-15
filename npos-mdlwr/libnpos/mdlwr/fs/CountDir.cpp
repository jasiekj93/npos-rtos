#include <libnpos/mdlwr/Api.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::mdlwr::fs::dir
{
    Status count(etl::string_view path, size_t& result)
    {
        sys::fs::Dir dir;
        auto status = sys::fs::dir::open(dir, path);

        if(status != sys::fs::Status::SUCCESS)
            return fromFsStatus(status);

        size_t entries = 0;
        sys::fs::Info entry;

        while((status = sys::fs::dir::read(dir, entry)) == sys::fs::Status::SUCCESS)
            entries++;

        auto closeStatus = sys::fs::dir::close(dir);

        if(status != sys::fs::Status::END_OF_DIRECTORY)
            return fromFsStatus(status);

        if(closeStatus != sys::fs::Status::SUCCESS)
            return fromFsStatus(closeStatus);

        result = entries;
        return Status::SUCCESS;
    }
}
