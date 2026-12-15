/**
 * @file Hexdump.cpp
 * @author Adrian Szczepanski
 * @date 23-10-2026
 */

#include "Hexdump.hpp"

#include <etl/span.h>
#include <etl/string.h>

#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

using namespace npos;
using namespace npos::console::program;

namespace
{
    using Line = etl::string<96>;

    void appendOffset(Line& line, uint32_t offset)
    {
        for(int shift = 24; shift >= 0; shift -= 8)
            npos::console::utils::text::appendHex(line, static_cast<uint8_t>(offset >> shift));
    }

    void format(Line& line, uint32_t offset, const uint8_t* data, size_t length)
    {
        line.clear();
        appendOffset(line, offset);
        line += "  ";

        for(size_t i = 0; i < Hexdump::BYTES_PER_LINE; ++i)
        {
            if(i < length)
                npos::console::utils::text::appendHex(line, data[i]);
            else
                line += "  ";

            line.push_back(' ');

            if(i == Hexdump::BYTES_PER_LINE / 2 - 1)
                line.push_back(' ');
        }

        line += " |";

        for(size_t i = 0; i < length; ++i)
            line.push_back(data[i] >= 0x20 and data[i] < 0x7F ? static_cast<char>(data[i]) : '.');

        line += "|\r\n";
    }
}

Hexdump::Hexdump()
    : Program("hexdump", "hexdump <file> - print file contents as hex and ASCII")
{
}

int Hexdump::start(etl::string_view args)
{
    if(not host)
        return 1;

    auto rest = args;
    auto name = utils::text::token(rest);

    if(name.empty())
        return usage("hexdump <file>");

    sys::Path path;

    if(not resolve(name, path))
        return 1;

    auto location = etl::string_view(path.c_str(), path.size());
    sys::fs::File file;
    auto status = sys::fs::file::open(file, location, sys::fs::READ_ONLY);

    if(status != sys::fs::Status::SUCCESS)
        return report(status, location);

    int exitCode = 0;
    uint8_t buffer[BYTES_PER_LINE];
    uint32_t offset = 0;
    size_t length = 0;
    Line line;

    while(true)
    {
        status = sys::fs::file::read(file, etl::span<uint8_t>(buffer, sizeof(buffer)), sizeof(buffer), length);

        if(status != sys::fs::Status::SUCCESS)
        {
            exitCode = report(status, location);
            break;
        }

        if(length == 0)
        {
            // Final line with the total size, like the classic hexdump.
            line.clear();
            appendOffset(line, offset);
            line += "\r\n";
            host->print(etl::string_view(line.c_str(), line.size()));
            break;
        }

        format(line, offset, buffer, length);
        host->print(etl::string_view(line.c_str(), line.size()));
        offset += static_cast<uint32_t>(length);
    }

    status = sys::fs::file::close(file);

    if(status != sys::fs::Status::SUCCESS)
        exitCode = report(status, location);

    return exitCode;
}
