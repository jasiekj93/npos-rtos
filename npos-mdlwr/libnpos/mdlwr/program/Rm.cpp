#include "Rm.hpp"

#include <libnpos/console/utils/Text.hpp>
#include <libnpos/mdlwr/Api.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::mdlwr::program
{
    Rm::Rm()
        : Program("rm", "rm [-r] [-f] <path>... - remove files, and directories with -r")
    {
    }

    int Rm::start(etl::string_view args)
    {
        if(not host)
            return 1;

        bool recursive = false;
        bool force = false;
        auto rest = args;

        if(not parseOptions(rest, "rf", recursive, force))
            return 1;

        if(rest.empty())
            return usage("rm [-r] [-f] <path>...");

        int exitCode = 0;

        while(not rest.empty())
        {
            auto name = console::utils::text::token(rest);
            sys::Path path;

            if(not resolve(name, path))
            {
                exitCode = 1;
                continue;
            }

            auto location = etl::string_view(path.c_str(), path.size());

            if(location == "/")
            {
                host->print("rm: refusing to remove '/'\r\n");
                exitCode = 1;
                continue;
            }

            // A directory can be opened, a file gives NOT_A_DIRECTORY.
            sys::fs::Dir dir;
            auto fsStatus = sys::fs::dir::open(dir, location);
            auto status = fromFsStatus(fsStatus);

            if(fsStatus == sys::fs::Status::SUCCESS)
            {
                sys::fs::dir::close(dir);
                status = recursive ? fs::dir::remove(location) : Status::IS_A_DIRECTORY;
            }
            else if(fsStatus == sys::fs::Status::NOT_A_DIRECTORY)
                status = fromFsStatus(sys::fs::file::remove(location));

            if(status == Status::NO_ENTRY and force)
                continue;

            if(status != Status::SUCCESS)
                exitCode = report(status, location);
        }

        return exitCode;
    }
}
