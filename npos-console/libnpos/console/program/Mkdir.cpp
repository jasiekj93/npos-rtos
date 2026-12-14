/**
 * @file Mkdir.cpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include "Mkdir.hpp"

using namespace npos;
using namespace npos::console::program;

Mkdir::Mkdir(Api& api)
    : Program(api, "mkdir", "mkdir <dir> - create a directory")
{
}

void Mkdir::start(Host& terminal, etl::string_view args)
{
    host = &terminal;
    auto rest = args;
    auto name = utils::text::token(rest);

    if(name.empty())
    {
        host->print("usage: mkdir <dir>\r\n");
        return host->exit(*this, 1);
    }

    if(not utils::text::resolve(host->getWorkingDirectory(), name, path))
    {
        host->print("mkdir: path too long\r\n");
        return host->exit(*this, 1);
    }

    waiting = true;
    sys::fs::api::dir::make(*this, etl::string_view(path.c_str(), path.size()));
}

void Mkdir::handleResponse(kernel::ipc::Message& message)
{
    if(message.type != sys::fs::msg::Type::DIR_MAKE or not waiting)
        return;

    waiting = false;
    auto status = static_cast<sys::fs::msg::dir::Make&>(message).getStatus();

    if(status == sys::fs::msg::Status::SUCCESS)
        return host->exit(*this, 0);

    host->print("mkdir: ");
    host->print(etl::string_view(path.c_str(), path.size()));
    host->print(": ");
    host->print(utils::text::describe(status));
    host->print("\r\n");
    host->exit(*this, 1);
}
