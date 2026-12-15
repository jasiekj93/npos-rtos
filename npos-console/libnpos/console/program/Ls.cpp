/**
 * @file Ls.cpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include "Ls.hpp"

#include <etl/string.h>

#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

using namespace npos;
using namespace npos::console::program;

Ls::Ls()
    : Program("ls", "ls [dir] - list directory")
{
}

int Ls::start(etl::string_view args)
{
    if(not host)
        return 1;

    auto rest = args;
    auto name = utils::text::token(rest);

    sys::Path path;

    if(not resolve(name, path))
        return 1;

    auto location = etl::string_view(path.c_str(), path.size());
    sys::fs::Dir dir;
    auto status = sys::fs::dir::open(dir, location);

    if(status != sys::fs::Status::SUCCESS)
        return report(status, location);

    int exitCode = 0;
    sys::fs::Info entry;
    etl::string<sys::MAX_PATH_LENGTH + 16> line;

    while(true)
    {
        status = sys::fs::dir::read(dir, entry);

        if(status == sys::fs::Status::END_OF_DIRECTORY)
            break;

        if(status != sys::fs::Status::SUCCESS)
        {
            exitCode = report(status, location);
            break;
        }

        line.clear();

        if(entry.type == sys::fs::Info::DIRECTORY)
            line.append("     <dir> ");
        else
        {
            utils::text::appendNumber(line, entry.size, 10);
            line.push_back(' ');
        }

        line.append(entry.path.c_str(), entry.path.size());

        if(entry.type == sys::fs::Info::DIRECTORY)
            line.push_back('/');

        line.append("\r\n");
        host->print(etl::string_view(line.c_str(), line.size()));
    }

    sys::fs::dir::close(dir);
    return exitCode;
}
