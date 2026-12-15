#include <libnpos/mdlwr/Api.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::mdlwr::fs::dir
{
    Status remove(etl::string_view path)
    {
        if(path.empty() or path == "/")
            return Status::INVALID_PARAMETER;

        sys::fs::Info entry;

        for(;;)
        {
            // Only one directory is open at a time (the filesystem has few slots of directories): the first entry is
            // taken, the directory is closed, and then the entry is removed, so the next round gets the next one.
            sys::fs::Dir dir;
            auto status = sys::fs::dir::open(dir, path);

            if(status != sys::fs::Status::SUCCESS)
                return fromFsStatus(status);

            status = sys::fs::dir::read(dir, entry);
            auto closeStatus = sys::fs::dir::close(dir);

            if(status == sys::fs::Status::END_OF_DIRECTORY)
                break;

            if(status != sys::fs::Status::SUCCESS)
                return fromFsStatus(status);

            if(closeStatus != sys::fs::Status::SUCCESS)
                return fromFsStatus(closeStatus);

            auto separator = (path.back() == '/') ? 0u : 1u;

            if(path.size() + separator + entry.path.size() > sys::MAX_PATH_LENGTH)
                return Status::INVALID_PARAMETER;

            sys::Path child(path.data(), path.size());

            if(separator != 0)
                child.push_back('/');

            child.append(entry.path.c_str(), entry.path.size());

            auto childView = etl::string_view(child.c_str(), child.size());
            auto result = (entry.type == sys::fs::Info::DIRECTORY)
                ? remove(childView)
                : fromFsStatus(sys::fs::file::remove(childView));

            if(result != Status::SUCCESS)
                return result;
        }

        return fromFsStatus(sys::fs::dir::remove(path));
    }
}
