#include "Program.hpp"

#include <libnpos/console/utils/Text.hpp>

using namespace npos;
using namespace npos::console;

bool Program::resolve(etl::string_view argument, sys::Path& path)
{
    if(utils::text::resolve(host->getWorkingDirectory(), argument, path))
        return true;

    host->print(name);
    host->print(": path too long\r\n");
    return false;
}

int Program::usage(etl::string_view text)
{
    host->print("usage: ");
    host->print(text);
    host->print("\r\n");
    return 1;
}

int Program::report(sys::fs::Status status, etl::string_view path)
{
    host->print(name);
    host->print(": ");
    host->print(path);
    host->print(": ");
    host->print(utils::text::describe(status));
    host->print("\r\n");
    return 1;
}
