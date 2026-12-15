/**
 * @file Touch.cpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include "Touch.hpp"

#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

using namespace npos;
using namespace npos::console::program;

Touch::Touch()
    : Program("touch", "touch <file> - create an empty file")
{
}

int Touch::start(etl::string_view args)
{
    if(not host)
        return 1;

    auto rest = args;
    auto name = utils::text::token(rest);

    if(name.empty())
        return usage("touch <file>");

    sys::Path path;

    if(not resolve(name, path))
        return 1;

    auto location = etl::string_view(path.c_str(), path.size());
    sys::fs::File file;
    auto status = sys::fs::file::open(file, location, static_cast<sys::fs::Flags>(sys::fs::WRITE_ONLY | sys::fs::CREATE));

    if(status != sys::fs::Status::SUCCESS)
        return report(status, location);

    status = sys::fs::file::close(file);

    return (status == sys::fs::Status::SUCCESS) ? 0 : report(status, location);
}
