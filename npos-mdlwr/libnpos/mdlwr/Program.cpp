#include "Program.hpp"

#include <libnpos/console/utils/Text.hpp>

using namespace npos;
using namespace npos::mdlwr;

int Program::report(Status status, etl::string_view path)
{
    host->print(getName());
    host->print(": ");
    host->print(path);
    host->print(": ");
    host->print(describe(status));
    host->print("\r\n");
    return 1;
}

bool Program::parseOptions(etl::string_view& arguments, etl::string_view allowed, bool& recursive, bool& force)
{
    for(;;)
    {
        auto rest = arguments;
        auto word = console::utils::text::token(rest);

        // "-" alone is a name, not an option.
        if(word.size() < 2 or word.front() != '-')
            return true;

        arguments = rest;

        if(word == "--")
            return true;

        for(auto letter : word.substr(1))
        {
            if(allowed.find(letter) == etl::string_view::npos)
            {
                host->print(getName());
                host->print(": invalid option -- '");
                host->print(etl::string_view(&letter, 1));
                host->print("'\r\n");
                return false;
            }

            if(letter == 'r')
                recursive = true;
            else if(letter == 'f')
                force = true;
        }
    }
}
