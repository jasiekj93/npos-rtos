/**
 * @file Ls.cpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include "Ls.hpp"

using namespace npos;
using namespace npos::console::program;

Ls::Ls(Api& api)
    : Program(api, "ls", "ls [dir] - list directory")
{
}

void Ls::start(Host& terminal, etl::string_view args)
{
    host = &terminal;
    auto rest = args;
    auto name = utils::text::token(rest);

    if(not utils::text::resolve(host->getWorkingDirectory(), name, path))
    {
        host->print("ls: path too long\r\n");
        return host->exit(*this, 1);
    }

    exitCode = 0;
    line.clear();
    offset = 0;
    state = State::OPENING;
    sys::fs::api::dir::open(*this, etl::string_view(path.c_str(), path.size()));
}

void Ls::resume()
{
    if(state == State::PRINTING)
        print();
}

void Ls::handleResponse(kernel::ipc::Message& message)
{
    switch(message.type)
    {
    case sys::fs::msg::Type::DIR_OPEN:
        return onOpen(static_cast<sys::fs::msg::dir::Open&>(message));
    case sys::fs::msg::Type::DIR_READ:
        return onRead(static_cast<sys::fs::msg::dir::Read&>(message));
    case sys::fs::msg::Type::DIR_CLOSE:
        return onClose();
    default:
        return;
    }
}

void Ls::onOpen(sys::fs::msg::dir::Open& response)
{
    if(state != State::OPENING)
        return;

    if(response.getStatus() != sys::fs::msg::Status::SUCCESS)
    {
        report(response.getStatus());
        state = State::IDLE;
        return host->exit(*this, exitCode);
    }

    dir = response.getOpened();
    readNext();
}

void Ls::onRead(sys::fs::msg::dir::Read& response)
{
    if(state != State::READING)
        return;

    auto status = response.getStatus();

    if(status == sys::fs::msg::Status::END_OF_DIRECTORY)
        return close();

    if(status != sys::fs::msg::Status::SUCCESS)
    {
        report(status);
        return close();
    }

    line.clear();
    offset = 0;

    if(entry.type == sys::fs::Info::DIRECTORY)
        line.append("     <dir> ");
    else
        { utils::text::appendNumber(line, entry.size, 10); line.push_back(' '); }

    auto name = entry.getName();
    line.append(name.data(), name.size());

    if(entry.type == sys::fs::Info::DIRECTORY)
        line.push_back('/');

    line.append("\r\n");
    state = State::PRINTING;
    print();
}

void Ls::onClose()
{
    if(state == State::CLOSING)
    {
        state = State::IDLE;
        host->exit(*this, exitCode);
    }
}

void Ls::print()
{
    offset += host->print(etl::string_view(line.c_str() + offset, line.size() - offset));

    if(offset >= line.size())
        readNext();
}

void Ls::readNext()
{
    state = State::READING;
    sys::fs::api::dir::read(*this, dir, entry);
}

void Ls::close()
{
    state = State::CLOSING;
    sys::fs::api::dir::close(*this, dir);
}

void Ls::report(sys::fs::msg::Status status)
{
    exitCode = 1;
    host->print("ls: ");
    host->print(etl::string_view(path.c_str(), path.size()));
    host->print(": ");
    host->print(utils::text::describe(status));
    host->print("\r\n");
}
