#include "Cat.hpp"

#include <libnpos/sys/fs/Api.hpp>

using namespace npos;
using namespace npos::console::program;

Cat::Cat()
    : Program("cat", "cat <file> - print file contents")
{
}

int Cat::start(etl::string_view args)
{
    if(not host)
        return 1;

    auto rest = args;
    auto name = utils::text::token(rest);

    if(name.empty())
        return usage("cat <file>");

    sys::Path path;

    if(not resolve(name, path))
        return 1;

    auto location = etl::string_view(path.c_str(), path.size());
    sys::fs::File file;
    auto status = sys::fs::file::open(file, location, sys::fs::READ_ONLY);

    if(status != sys::fs::Status::SUCCESS)
        return report(status, location);

    int exitCode = 0;
    uint8_t buffer[64];
    size_t bytesRead = 0;

    while(true)
    {
        status = sys::fs::file::read(file, etl::span<uint8_t>(buffer, sizeof(buffer)), sizeof(buffer), bytesRead);

        if(status != sys::fs::Status::SUCCESS)
        {
            exitCode = report(status, location);
            break;
        }

        if(bytesRead == 0)
            break;

        host->print(etl::string_view(reinterpret_cast<const char*>(buffer), bytesRead));
    }

    status = sys::fs::file::close(file);

    if(status != sys::fs::Status::SUCCESS)
        exitCode = report(status, location);

    return exitCode;
}
