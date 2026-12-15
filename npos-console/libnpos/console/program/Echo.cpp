/**
 * @file Echo.cpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include "Echo.hpp"

#include <etl/span.h>
#include <etl/string.h>

#include <libnpos/console/Terminal.hpp>
#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

using namespace npos;
using namespace npos::console::program;

Echo::Echo()
    : Program("echo", "echo <text> [> | >> <file>] - print or write text")
{
}

int Echo::start(etl::string_view args)
{
    if(not host)
        return 1;

    auto redirect = args.find('>');

    if(redirect == etl::string_view::npos)
    {
        host->print(utils::text::trim(args));
        host->print("\r\n");
        return 0;
    }

    auto body = utils::text::trim(args.substr(0, redirect));
    auto target = args.substr(redirect);
    bool append = target.size() > 1 and target[1] == '>';
    target.remove_prefix(append ? 2 : 1);
    auto name = utils::text::token(target);

    etl::string<Terminal::LINE_SIZE + 1> data;

    if(name.empty() or body.size() + 1 > data.capacity())
        return usage("echo <text> [> | >> <file>]");

    sys::Path path;

    if(not resolve(name, path))
        return 1;

    data.assign(body.data(), body.size());
    data.push_back('\n');

    auto location = etl::string_view(path.c_str(), path.size());
    auto flags = sys::fs::WRITE_ONLY | sys::fs::CREATE | (append ? sys::fs::APPEND : sys::fs::TRUNCATE);
    sys::fs::File file;
    auto status = sys::fs::file::open(file, location, static_cast<sys::fs::Flags>(flags));

    if(status != sys::fs::Status::SUCCESS)
        return report(status, location);

    int exitCode = 0;
    status = sys::fs::file::write(file, etl::span<const uint8_t>(reinterpret_cast<const uint8_t*>(data.c_str()), data.size()));

    if(status != sys::fs::Status::SUCCESS)
        exitCode = report(status, location);

    status = sys::fs::file::close(file);

    if(status != sys::fs::Status::SUCCESS)
        exitCode = report(status, location);

    return exitCode;
}
