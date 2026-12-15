/**
 * @file Rm.cpp
 * @author Adrian Szczepanski
 * @date 30-10-2026
 */

#include "Rm.hpp"

#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

using namespace npos;
using namespace npos::console::program;

Rm::Rm()
    : Program("rm", "rm <path> - remove a file")
{
}

int Rm::start(etl::string_view args)
{
    if(not host)
        return 1;

    auto rest = args;
    auto name = utils::text::token(rest);

    if(name.empty() or not utils::text::trim(rest).empty())
        return usage("rm <path>");

    sys::Path path;

    if(not resolve(name, path))
        return 1;

    auto location = etl::string_view(path.c_str(), path.size());
    auto status = sys::fs::file::remove(location);

    return (status == sys::fs::Status::SUCCESS) ? 0 : report(status, location);
}
