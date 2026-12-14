/**
 * @file Hexdump.cpp
 * @author Adrian Szczepanski
 * @date 23-10-2026
 */

#include "Hexdump.hpp"

using namespace npos;
using namespace npos::console::program;

Hexdump::Hexdump(Api& api)
    : Program(api, "hexdump", "hexdump <file> - print file contents as hex and ASCII")
{
}

void Hexdump::start(Host& terminal, etl::string_view args)
{
    host = &terminal;
    auto rest = args;
    auto name = utils::text::token(rest);

    if(name.empty())
    {
        host->print("usage: hexdump <file>\r\n");
        return host->exit(*this, 1);
    }

    if(not utils::text::resolve(host->getWorkingDirectory(), name, path))
    {
        host->print("hexdump: path too long\r\n");
        return host->exit(*this, 1);
    }

    exitCode = 0;
    fileOffset = 0;
    line.clear();
    printed = 0;
    waiting = false;
    state = State::OPENING;
    sys::fs::api::file::open(*this, etl::string_view(path.c_str(), path.size()), sys::fs::Flags::READ_ONLY);
}

void Hexdump::resume()
{
    if(waiting)
        print();
}

void Hexdump::handleResponse(kernel::ipc::Message& message)
{
    switch(message.type)
    {
    case sys::fs::msg::Type::FILE_OPEN:
        return onOpen(static_cast<sys::fs::msg::file::Open&>(message));
    case sys::fs::msg::Type::FILE_READ:
        return onRead(static_cast<sys::fs::msg::file::Read&>(message));
    case sys::fs::msg::Type::FILE_CLOSE:
        return onClose();
    default:
        return;
    }
}

void Hexdump::onOpen(sys::fs::msg::file::Open& response)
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
    state = State::READING;
    readNext();
}

void Hexdump::onRead(sys::fs::msg::file::Read& response)
{
    if(state != State::READING)
        return;

    if(response.getStatus() != sys::fs::msg::Status::SUCCESS)
    {
        report(response.getStatus());
        return close();
    }

    length = response.getOutputLength();

    if(length == 0)
    {
        // Final line with the total size, like the classic hexdump.
        line.clear();
        appendOffset(fileOffset);
        line += "\r\n";
        printed = 0;
        finishing = true;
        return print();
    }

    format();
    finishing = false;
    printed = 0;
    print();
}

void Hexdump::onClose()
{
    if(state == State::CLOSING)
    {
        state = State::IDLE;
        host->exit(*this, exitCode);
    }
}

void Hexdump::appendHex(uint32_t value, int digits)
{
    static constexpr char HEX[] = "0123456789abcdef";
    for(int shift = (digits - 1) * 4; shift >= 0; shift -= 4)
        line.push_back(HEX[(value >> shift) & 0xF]);
}

void Hexdump::appendOffset(size_t offset)
{
    appendHex(static_cast<uint32_t>(offset), 8);
}

void Hexdump::format()
{
    line.clear();
    appendOffset(fileOffset);
    line += "  ";

    for(size_t i = 0; i < BYTES_PER_LINE; ++i)
    {
        if(i < length)
            appendHex(buffer[i], 2);
        else
            line += "  ";

        line.push_back(' ');
        if(i == BYTES_PER_LINE / 2 - 1)
            line.push_back(' ');
    }

    line += " |";
    for(size_t i = 0; i < length; ++i)
        line.push_back(buffer[i] >= 0x20 and buffer[i] < 0x7F ? static_cast<char>(buffer[i]) : '.');
    line += "|\r\n";

    fileOffset += length;
}

void Hexdump::print()
{
    printed += host->print(etl::string_view(line.c_str() + printed, line.size() - printed));

    waiting = printed < line.size();
    if(waiting)
        return;

    if(finishing)
        return close();

    readNext();
}

void Hexdump::readNext()
{
    sys::fs::api::file::read(*this, file, BYTES_PER_LINE, etl::span<uint8_t>(buffer, sizeof(buffer)));
}

void Hexdump::close()
{
    state = State::CLOSING;
    sys::fs::api::file::close(*this, file);
}

void Hexdump::report(sys::fs::msg::Status status)
{
    exitCode = 1;
    host->print("hexdump: ");
    host->print(etl::string_view(path.c_str(), path.size()));
    host->print(": ");
    host->print(utils::text::describe(status));
    host->print("\r\n");
}
