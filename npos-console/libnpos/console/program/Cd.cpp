/**
 * @file Cd.cpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include "Cd.hpp"

#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

using namespace npos;
using namespace npos::console::program;

Cd::Cd()
    : Program("cd", "cd [dir] - change working directory")
{
}

int Cd::start(etl::string_view args)
{
    if(not host)
        return 1;

    auto rest = args;
    auto name = utils::text::token(rest);

    if(name.empty())
        name = "/";

    sys::Path path;

    if(not resolve(name, path))
        return 1;

    auto location = etl::string_view(path.c_str(), path.size());
    sys::fs::Dir dir;
    auto status = sys::fs::dir::open(dir, location);

    if(status != sys::fs::Status::SUCCESS)
        return report(status, location);

    host->setWorkingDirectory(location);
    sys::fs::dir::close(dir);
    return 0;
}
