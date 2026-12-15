/**
 * @file Mkdir.cpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include "Mkdir.hpp"

#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

using namespace npos;
using namespace npos::console::program;

Mkdir::Mkdir()
    : Program("mkdir", "mkdir <dir> - create a directory")
{
}

int Mkdir::start(etl::string_view args)
{
    if(not host)
        return 1;

    auto rest = args;
    auto name = utils::text::token(rest);

    if(name.empty())
        return usage("mkdir <dir>");

    sys::Path path;

    if(not resolve(name, path))
        return 1;

    auto location = etl::string_view(path.c_str(), path.size());
    auto status = sys::fs::dir::make(location);

    return (status == sys::fs::Status::SUCCESS) ? 0 : report(status, location);
}
