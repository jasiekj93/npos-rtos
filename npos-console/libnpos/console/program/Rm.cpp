/**
 * @file Rm.cpp
 * @author Adrian Szczepanski
 * @date 30-10-2026
 */

#include "Rm.hpp"

using namespace npos;
using namespace npos::console::program;

Rm::Rm(Api& api)
    : Program(api, "rm", "rm <path> - remove a file")
{
}

void Rm::start(Host& terminal, etl::string_view args)
{
    host = &terminal;

    auto rest = args;
    auto name = utils::text::token(rest);

    if(name.empty() or not utils::text::trim(rest).empty())
    {
        host->print("usage: rm <path>\r\n");
        return host->exit(*this, 1);
    }

    if(not utils::text::resolve(host->getWorkingDirectory(), name, path))
    {
        host->print("rm: path too long\r\n");
        return host->exit(*this, 1);
    }

    waiting = true;
    sys::fs::api::file::remove(*this, etl::string_view(path.c_str(), path.size()));
}

void Rm::handleResponse(kernel::ipc::Message& message)
{
    if(not waiting or message.type != sys::fs::msg::Type::FILE_REMOVE)
        return;

    waiting = false;
    auto status = static_cast<sys::fs::msg::file::Remove&>(message).getStatus();

    if(status == sys::fs::msg::Status::SUCCESS)
        return host->exit(*this, 0);

    host->print("rm: ");
    host->print(etl::string_view(path.c_str(), path.size()));
    host->print(": ");
    host->print(utils::text::describe(status));
    host->print("\r\n");
    host->exit(*this, 1);
}
