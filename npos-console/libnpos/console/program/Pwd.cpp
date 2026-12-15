/**
 * @file Pwd.cpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include "Pwd.hpp"

using namespace npos::console::program;

Pwd::Pwd()
    : Program("pwd", "pwd - print working directory")
{
}

int Pwd::start(etl::string_view)
{
    if(not host)
        return 1;

    host->print(host->getWorkingDirectory());
    host->print("\r\n");
    return 0;
}
