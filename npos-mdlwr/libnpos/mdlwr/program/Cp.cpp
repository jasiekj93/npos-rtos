#include "Cp.hpp"

#include <libnpos/console/utils/Text.hpp>
#include <libnpos/mdlwr/Api.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::mdlwr::program
{
    Cp::Cp()
        : Program("cp", "cp [-r] [-f] <source> <target> - copy a file, or a directory with -r")
    {
    }

    int Cp::start(etl::string_view args)
    {
        if(not host)
            return 1;

        bool recursive = false;
        bool force = false;
        auto rest = args;

        if(not parseOptions(rest, "rf", recursive, force))
            return 1;

        auto sourceName = console::utils::text::token(rest);
        auto targetName = console::utils::text::token(rest);

        if(sourceName.empty() or targetName.empty() or not rest.empty())
            return usage("cp [-r] [-f] <source> <target>");

        sys::Path sourcePath;
        sys::Path targetPath;

        if(not resolve(sourceName, sourcePath) or not resolve(targetName, targetPath))
            return 1;

        auto from = etl::string_view(sourcePath.c_str(), sourcePath.size());
        auto to = etl::string_view(targetPath.c_str(), targetPath.size());

        if(from == to)
        {
            host->print("cp: ");
            host->print(from);
            host->print(" and ");
            host->print(to);
            host->print(" are the same\r\n");
            return 1;
        }

        // A directory can be opened, a file gives NOT_A_DIRECTORY.
        sys::fs::Dir dir;
        auto fsStatus = sys::fs::dir::open(dir, from);
        auto sourceIsDirectory = (fsStatus == sys::fs::Status::SUCCESS);

        if(sourceIsDirectory)
            sys::fs::dir::close(dir);
        else if(fsStatus != sys::fs::Status::NOT_A_DIRECTORY)
            return report(fromFsStatus(fsStatus), from);

        if(sourceIsDirectory and not recursive)
        {
            host->print("cp: -r not specified, omitting directory ");
            host->print(from);
            host->print("\r\n");
            return 1;
        }

        auto status = sourceIsDirectory ? fs::dir::copy(from, to) : fs::file::copy(from, to);

        if(status == Status::ENTRY_EXISTS and force)
        {
            fsStatus = sys::fs::dir::open(dir, to);
            auto targetIsDirectory = (fsStatus == sys::fs::Status::SUCCESS);

            if(targetIsDirectory)
                sys::fs::dir::close(dir);

            if(sourceIsDirectory != targetIsDirectory)
                return report(sourceIsDirectory ? Status::NOT_A_DIRECTORY : Status::IS_A_DIRECTORY, to);

            // Removing the target would remove the source too.
            if(from.size() > to.size() and from.compare(0, to.size(), to) == 0 and (to == "/" or from[to.size()] == '/'))
                return report(Status::INVALID_PARAMETER, to);

            status = targetIsDirectory ? fs::dir::remove(to) : fromFsStatus(sys::fs::file::remove(to));

            if(status == Status::SUCCESS)
                status = sourceIsDirectory ? fs::dir::copy(from, to) : fs::file::copy(from, to);
        }

        return (status == Status::SUCCESS) ? 0 : report(status, to);
    }
}
