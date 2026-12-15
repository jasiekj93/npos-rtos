#include <libnpos/mdlwr/Api.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::mdlwr::fs::dir
{
    Status copy(etl::string_view oldPath, etl::string_view newPath)
    {
        if(oldPath.empty() or newPath.empty())
            return Status::INVALID_PARAMETER;

        // A copy inside of the directory would be copied again and again: "/a" to "/a/b".
        auto inside = newPath.size() > oldPath.size() and newPath.compare(0, oldPath.size(), oldPath) == 0
            and (oldPath.back() == '/' or newPath[oldPath.size()] == '/');

        if(inside)
            return Status::INVALID_PARAMETER;

        // The old directory is checked before the new one is made, otherwise an empty one would stay after a typo.
        sys::fs::Dir dir;
        auto status = sys::fs::dir::open(dir, oldPath);

        if(status != sys::fs::Status::SUCCESS)
            return fromFsStatus(status);

        status = sys::fs::dir::close(dir);

        if(status != sys::fs::Status::SUCCESS)
            return fromFsStatus(status);

        status = sys::fs::dir::make(newPath);

        if(status != sys::fs::Status::SUCCESS)
            return fromFsStatus(status);

        sys::fs::Info entry;

        for(size_t index = 0;; index++)
        {
            // Only one directory is open at a time (the filesystem has few slots of directories): it is opened for
            // every entry and the entries that are done are skipped.
            status = sys::fs::dir::open(dir, oldPath);

            if(status != sys::fs::Status::SUCCESS)
                return fromFsStatus(status);

            for(size_t skipped = 0; skipped <= index and status == sys::fs::Status::SUCCESS; skipped++)
                status = sys::fs::dir::read(dir, entry);

            auto closeStatus = sys::fs::dir::close(dir);

            if(status == sys::fs::Status::END_OF_DIRECTORY)
                break;

            if(status != sys::fs::Status::SUCCESS)
                return fromFsStatus(status);

            if(closeStatus != sys::fs::Status::SUCCESS)
                return fromFsStatus(closeStatus);

            auto oldSeparator = (oldPath.back() == '/') ? 0u : 1u;
            auto newSeparator = (newPath.back() == '/') ? 0u : 1u;

            if(oldPath.size() + oldSeparator + entry.path.size() > sys::MAX_PATH_LENGTH
                or newPath.size() + newSeparator + entry.path.size() > sys::MAX_PATH_LENGTH)
            {
                return Status::INVALID_PARAMETER;
            }

            sys::Path oldChild(oldPath.data(), oldPath.size());
            sys::Path newChild(newPath.data(), newPath.size());

            if(oldSeparator != 0)
                oldChild.push_back('/');

            if(newSeparator != 0)
                newChild.push_back('/');

            oldChild.append(entry.path.c_str(), entry.path.size());
            newChild.append(entry.path.c_str(), entry.path.size());

            auto oldView = etl::string_view(oldChild.c_str(), oldChild.size());
            auto newView = etl::string_view(newChild.c_str(), newChild.size());
            auto result = (entry.type == sys::fs::Info::DIRECTORY) ? copy(oldView, newView) : file::copy(oldView, newView);

            if(result != Status::SUCCESS)
                return result;
        }

        return Status::SUCCESS;
    }
}
