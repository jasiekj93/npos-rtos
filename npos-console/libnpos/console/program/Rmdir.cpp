/**
 * @file Rmdir.cpp
 * @author Adrian Szczepanski
 * @date 30-10-2026
 */

#include "Rmdir.hpp"

using namespace npos;
using namespace npos::console::program;

Rmdir::Rmdir(Api& api)
    : Program(api, "rmdir", "rmdir <path> - remove an empty directory")
{
}

void Rmdir::start(Host& terminal, etl::string_view args)
{
    host = &terminal;

    auto rest = args;
    auto name = utils::text::token(rest);

    if(name.empty() or not utils::text::trim(rest).empty())
    {
        host->print("usage: rmdir <path>\r\n");
        return host->exit(*this, 1);
    }

    if(not utils::text::resolve(host->getWorkingDirectory(), name, path))
    {
        host->print("rmdir: path too long\r\n");
        return host->exit(*this, 1);
    }

    waiting = true;
    sys::fs::api::dir::remove(*this, etl::string_view(path.c_str(), path.size()));
}

void Rmdir::handleResponse(kernel::ipc::Message& message)
{
    if(not waiting or message.type != sys::fs::msg::Type::DIR_REMOVE)
        return;

    waiting = false;
    auto status = static_cast<sys::fs::msg::dir::Remove&>(message).getStatus();

    if(status == sys::fs::msg::Status::SUCCESS)
        return host->exit(*this, 0);

    host->print("rmdir: ");
    host->print(etl::string_view(path.c_str(), path.size()));
    host->print(": ");
    host->print(utils::text::describe(status));
    host->print("\r\n");
    host->exit(*this, 1);
}
