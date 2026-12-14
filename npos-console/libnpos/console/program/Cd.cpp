/**
 * @file Cd.cpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include "Cd.hpp"

using namespace npos;
using namespace npos::console::program;

Cd::Cd(Api& api)
    : Program(api, "cd", "cd [dir] - change working directory")
{
}

void Cd::start(Host& terminal, etl::string_view args)
{
    host = &terminal;
    auto rest = args;
    auto name = utils::text::token(rest);

    if(name.empty())
        name = "/";

    if(not utils::text::resolve(host->getWorkingDirectory(), name, path))
    {
        host->print("cd: path too long\r\n");
        return host->exit(*this, 1);
    }

    exitCode = 0;
    state = State::OPENING;
    sys::fs::api::dir::open(*this, etl::string_view(path.c_str(), path.size()));
}

void Cd::handleResponse(kernel::ipc::Message& message)
{
    if(message.type == sys::fs::msg::Type::DIR_OPEN and state == State::OPENING)
    {
        auto& response = static_cast<sys::fs::msg::dir::Open&>(message);

        if(response.getStatus() != sys::fs::msg::Status::SUCCESS)
        {
            exitCode = 1;
            host->print("cd: ");
            host->print(etl::string_view(path.c_str(), path.size()));
            host->print(": ");
            host->print(utils::text::describe(response.getStatus()));
            host->print("\r\n");
            state = State::IDLE;
            return host->exit(*this, exitCode);
        }

        host->setWorkingDirectory(etl::string_view(path.c_str(), path.size()));
        state = State::CLOSING;
        sys::fs::api::dir::close(*this, response.getOpened());
    }
    else if(message.type == sys::fs::msg::Type::DIR_CLOSE and state == State::CLOSING)
    {
        state = State::IDLE;
        host->exit(*this, exitCode);
    }
}
