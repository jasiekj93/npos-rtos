/**
 * @file Touch.cpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include "Touch.hpp"

using namespace npos;
using namespace npos::console::program;

Touch::Touch(Api& api)
    : Program(api, "touch", "touch <file> - create an empty file")
{
}

void Touch::start(Host& terminal, etl::string_view args)
{
    host = &terminal;
    auto rest = args;
    auto name = utils::text::token(rest);

    if(name.empty())
    {
        host->print("usage: touch <file>\r\n");
        return host->exit(*this, 1);
    }

    if(not utils::text::resolve(host->getWorkingDirectory(), name, path))
    {
        host->print("touch: path too long\r\n");
        return host->exit(*this, 1);
    }

    exitCode = 0;
    state = State::OPENING;
    sys::fs::api::file::open(*this, etl::string_view(path.c_str(), path.size()),
        sys::fs::Flags::WRITE_ONLY | sys::fs::Flags::CREATE);
}

void Touch::handleResponse(kernel::ipc::Message& message)
{
    if(message.type == sys::fs::msg::Type::FILE_OPEN and state == State::OPENING)
    {
        auto& response = static_cast<sys::fs::msg::file::Open&>(message);

        if(response.getStatus() != sys::fs::msg::Status::SUCCESS)
        {
            report(response.getStatus());
            state = State::IDLE;
            return host->exit(*this, exitCode);
        }

        state = State::CLOSING;
        sys::fs::api::file::close(*this, response.getOpened());
    }
    else if(message.type == sys::fs::msg::Type::FILE_CLOSE and state == State::CLOSING)
    {
        state = State::IDLE;
        host->exit(*this, exitCode);
    }
}

void Touch::report(sys::fs::msg::Status status)
{
    exitCode = 1;
    host->print("touch: ");
    host->print(etl::string_view(path.c_str(), path.size()));
    host->print(": ");
    host->print(utils::text::describe(status));
    host->print("\r\n");
}
