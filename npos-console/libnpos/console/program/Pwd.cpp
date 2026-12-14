/**
 * @file Pwd.cpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include "Pwd.hpp"

using namespace npos::console::program;

Pwd::Pwd(Api& api)
    : Program(api, "pwd", "pwd - print working directory")
{
}

void Pwd::start(Host& host, etl::string_view)
{
    host.print(host.getWorkingDirectory());
    host.print("\r\n");
    host.exit(*this, 0);
}

void Pwd::handleResponse(kernel::ipc::Message&)
{
}
