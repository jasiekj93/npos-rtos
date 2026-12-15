#include <libnpos/mdlwr/Api.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::mdlwr::fs::dir
{
    Status move(etl::string_view oldPath, etl::string_view newPath)
    {
        auto status = sys::fs::rename(oldPath, newPath);

        if(status != sys::fs::Status::CROSS_FILESYSTEM)
            return fromFsStatus(status);

        // The old directory is removed only when the whole copy is made.
        auto result = copy(oldPath, newPath);

        if(result != Status::SUCCESS)
            return result;

        return remove(oldPath);
    }
}
