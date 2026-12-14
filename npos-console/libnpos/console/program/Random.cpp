/**
 * @file Random.cpp
 * @author Adrian Szczepanski
 * @date 19-10-2026
 */

#include "Random.hpp"

using namespace npos;
using namespace npos::console::program;

Random::Random(Api& api, uint32_t seed)
    : Program(api, "random", "random <size> [> | >> <file>] - random bytes as hex or written to a file")
    , generator(seed)
{
}

void Random::start(Host& terminal, etl::string_view args)
{
    host = &terminal;
    exitCode = 0;
    offset = 0;
    waiting = false;
    line.clear();

    auto redirect = args.find('>');
    auto size = utils::text::trim(redirect == etl::string_view::npos ? args : args.substr(0, redirect));

    if(not utils::text::parseNumber(size, remaining))
    {
        host->print("usage: random <size> [> | >> <file>]\r\n");
        return host->exit(*this, 1);
    }

    if(redirect == etl::string_view::npos)
    {
        state = State::PRINTING;
        return printNext();
    }

    auto target = args.substr(redirect);
    bool append = target.size() > 1 and target[1] == '>';
    target.remove_prefix(append ? 2 : 1);
    auto name = utils::text::token(target);

    if(name.empty())
    {
        host->print("usage: random <size> [> | >> <file>]\r\n");
        return host->exit(*this, 1);
    }

    if(not utils::text::resolve(host->getWorkingDirectory(), name, path))
    {
        host->print("random: path too long\r\n");
        return host->exit(*this, 1);
    }

    state = State::OPENING;
    sys::fs::api::file::open(*this, etl::string_view(path.c_str(), path.size()),
        sys::fs::Flags::WRITE_ONLY | sys::fs::Flags::CREATE | (append ? sys::fs::Flags::APPEND : sys::fs::Flags::TRUNCATE));
}

void Random::resume()
{
    if(waiting and state == State::PRINTING)
        printNext();
}

void Random::handleResponse(kernel::ipc::Message& message)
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

uint8_t Random::nextByte()
{
    if(bytesLeft == 0)
    {
        word = generator();
        bytesLeft = 4;
    }

    auto value = static_cast<uint8_t>(word & 0xff);
    word >>= 8;
    bytesLeft--;
    return value;
}

void Random::printNext()
{
    while(true)
    {
        waiting = false;

        if(offset == line.size())
        {
            if(remaining == 0)
            {
                state = State::IDLE;
                return host->exit(*this, 0);
            }

            auto count = remaining < BYTES_PER_LINE ? remaining : BYTES_PER_LINE;
            line.clear();
            offset = 0;

            for(size_t i = 0; i < count; i++)
                utils::text::appendHex(line, nextByte());

            line.append("\r\n");
            remaining -= static_cast<uint32_t>(count);
        }

        offset += host->print(etl::string_view(line.data() + offset, line.size() - offset));

        if(offset < line.size())
        {
            waiting = true;
            return;
        }
    }
}

void Random::onOpen(sys::fs::msg::file::Open& response)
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
    writeNext();
}

void Random::onWrite(sys::fs::msg::file::Write& response)
{
    if(state != State::WRITING)
        return;

    if(response.getStatus() != sys::fs::msg::Status::SUCCESS)
    {
        report(response.getStatus());
        return close();
    }

    remaining -= static_cast<uint32_t>(chunk);
    writeNext();
}

void Random::onClose()
{
    if(state == State::CLOSING)
    {
        state = State::IDLE;
        host->exit(*this, exitCode);
    }
}

void Random::writeNext()
{
    if(remaining == 0)
        return close();

    chunk = remaining < sizeof(buffer) ? remaining : sizeof(buffer);

    for(size_t i = 0; i < chunk; i++)
        buffer[i] = nextByte();

    sys::fs::api::file::write(*this, file, etl::span<const uint8_t>(buffer, chunk));
}

void Random::close()
{
    state = State::CLOSING;
    sys::fs::api::file::close(*this, file);
}

void Random::report(sys::fs::msg::Status status)
{
    exitCode = 1;
    host->print("random: ");
    host->print(etl::string_view(path.c_str(), path.size()));
    host->print(": ");
    host->print(utils::text::describe(status));
    host->print("\r\n");
}
