#include <libnpos/mdlwr/Api.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::mdlwr::fs::file
{
    Status move(etl::string_view oldPath, etl::string_view newPath)
    {
        // Rename does not replace what is there (a move onto itself is ENTRY_EXISTS too), so nothing is lost.
        auto status = sys::fs::rename(oldPath, newPath);

        if(status != sys::fs::Status::CROSS_FILESYSTEM)
            return fromFsStatus(status);

        // The old file is removed only when the whole copy is made.
        auto result = copy(oldPath, newPath);

        if(result != Status::SUCCESS)
            return result;

        return fromFsStatus(sys::fs::file::remove(oldPath));
    }
}
