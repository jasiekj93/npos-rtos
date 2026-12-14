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
    {
        host->print("usage: cat <file>\r\n");
        return 1;
    }

    sys::Path path;

    if(not utils::text::resolve(host->getWorkingDirectory(), name, path))
    {
        host->print("cat: path too long\r\n");
        return 1;
    }

    sys::fs::File file;
    auto status = sys::fs::file::open(file, etl::string_view(path.c_str(), path.size()), sys::fs::Flag::READ_ONLY);

    if(status != sys::fs::Status::SUCCESS)
    {
        report(status, path);
        return 1;
    }

    uint8_t buffer[64];

    size_t bytesRead = 0;

    while(true)
    {
        status = sys::fs::file::read(file, etl::span<uint8_t>(buffer, sizeof(buffer)), sizeof(buffer), bytesRead);

        if(status != sys::fs::Status::SUCCESS)
        {
            report(status, path);
            break;
        }

        if(bytesRead == 0)
            break;

        host->print(etl::string_view(reinterpret_cast<const char*>(buffer), bytesRead));
    }

    status = sys::fs::file::close(file);

    if(status != sys::fs::Status::SUCCESS)
    {
        report(status, path);
    }
}

int Cat::report(sys::fs::Status status, etl::string_view path)
{
    host->print("cat: ");
    host->print(path);
    host->print(": ");
    host->print(utils::text::describe(status));
    host->print("\r\n");

    return 1;
}
