/**
 * @file Echo.cpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include "Echo.hpp"

using namespace npos;
using namespace npos::console::program;

Echo::Echo(Api& api)
    : Program(api, "echo", "echo <text> [> | >> <file>] - print or write text")
{
}

void Echo::start(Host& terminal, etl::string_view args)
{
    host = &terminal;
    exitCode = 0;

    auto redirect = args.find('>');

    if(redirect == etl::string_view::npos)
    {
        host->print(utils::text::trim(args));
        host->print("\r\n");
        return host->exit(*this, 0);
    }

    auto body = utils::text::trim(args.substr(0, redirect));
    auto target = args.substr(redirect);
    bool append = target.size() > 1 and target[1] == '>';
    target.remove_prefix(append ? 2 : 1);
    auto name = utils::text::token(target);

    if(name.empty() or body.size() + 1 > data.capacity())
    {
        host->print("usage: echo <text> [> | >> <file>]\r\n");
        return host->exit(*this, 1);
    }

    if(not utils::text::resolve(host->getWorkingDirectory(), name, path))
    {
        host->print("echo: path too long\r\n");
        return host->exit(*this, 1);
    }

    data.assign(body.data(), body.size());
    data.push_back('\n');
    state = State::OPENING;

    sys::fs::api::file::open(*this, etl::string_view(path.c_str(), path.size()),
        sys::fs::Flags::WRITE_ONLY | sys::fs::Flags::CREATE | (append ? sys::fs::Flags::APPEND : sys::fs::Flags::TRUNCATE));
}

void Echo::handleResponse(kernel::ipc::Message& message)
{
    switch(message.type)
    {
    case sys::fs::msg::Type::FILE_OPEN:
        return onOpen(static_cast<sys::fs::msg::file::Open&>(message));
    case sys::fs::msg::Type::FILE_WRITE:
        return onWrite(static_cast<sys::fs::msg::file::Write&>(message));
    case sys::fs::msg::Type::FILE_CLOSE:
        return onClose();
    default:
        return;
    }
}

void Echo::onOpen(sys::fs::msg::file::Open& response)
{
    if(state != State::OPENING)
        return;

    if(response.getStatus() != sys::fs::msg::Status::SUCCESS)
    {
        report(response.getStatus());
        state = State::IDLE;
        return host->exit(*this, exitCode);
    }

    file = response.getOpened();
    state = State::WRITING;
    sys::fs::api::file::write(*this, file, etl::span<const uint8_t>(reinterpret_cast<const uint8_t*>(data.c_str()), data.size()));
}

void Echo::onWrite(sys::fs::msg::file::Write& response)
{
    if(state != State::WRITING)
        return;

    if(response.getStatus() != sys::fs::msg::Status::SUCCESS)
        report(response.getStatus());

    state = State::CLOSING;
    sys::fs::api::file::close(*this, file);
}

void Echo::onClose()
{
    if(state == State::CLOSING)
    {
        state = State::IDLE;
        host->exit(*this, exitCode);
    }
}

void Echo::report(sys::fs::msg::Status status)
{
    exitCode = 1;
    host->print("echo: ");
    host->print(etl::string_view(path.c_str(), path.size()));
    host->print(": ");
    host->print(utils::text::describe(status));
    host->print("\r\n");
}
