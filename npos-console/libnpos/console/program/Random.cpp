/**
 * @file Random.cpp
 * @author Adrian Szczepanski
 * @date 19-10-2026
 */

#include "Random.hpp"

#include <etl/span.h>
#include <etl/string.h>

#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

using namespace npos;
using namespace npos::console::program;

Random::Random(uint32_t seed)
    : Program("random", "random <size> [> | >> <file>] - random bytes as hex or written to a file")
    , generator(seed)
{
}

int Random::start(etl::string_view args)
{
    if(not host)
        return 1;

    static constexpr char USAGE[] = "random <size> [> | >> <file>]";

    auto redirect = args.find('>');
    auto text = utils::text::trim(redirect == etl::string_view::npos ? args : args.substr(0, redirect));
    uint32_t size = 0;

    if(not utils::text::parseNumber(text, size))
        return usage(USAGE);

    if(redirect == etl::string_view::npos)
        return print(size);

    auto target = args.substr(redirect);
    bool append = target.size() > 1 and target[1] == '>';
    target.remove_prefix(append ? 2 : 1);
    auto name = utils::text::token(target);

    if(name.empty())
        return usage(USAGE);

    sys::Path path;

    if(not resolve(name, path))
        return 1;

    return write(etl::string_view(path.c_str(), path.size()), size, append);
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

int Random::print(uint32_t size)
{
    etl::string<BYTES_PER_LINE * 2 + 2> line;

    while(size > 0)
    {
        auto count = size < BYTES_PER_LINE ? size : BYTES_PER_LINE;
        line.clear();

        for(size_t i = 0; i < count; i++)
            utils::text::appendHex(line, nextByte());

        line.append("\r\n");
        host->print(etl::string_view(line.c_str(), line.size()));
        size -= static_cast<uint32_t>(count);
    }

    return 0;
}

int Random::write(etl::string_view path, uint32_t size, bool append)
{
    auto flags = sys::fs::WRITE_ONLY | sys::fs::CREATE | (append ? sys::fs::APPEND : sys::fs::TRUNCATE);
    sys::fs::File file;
    auto status = sys::fs::file::open(file, path, static_cast<sys::fs::Flags>(flags));

    if(status != sys::fs::Status::SUCCESS)
        return report(status, path);

    int exitCode = 0;
    uint8_t buffer[64];

    while(size > 0)
    {
        size_t chunk = size < sizeof(buffer) ? size : sizeof(buffer);

        for(size_t i = 0; i < chunk; i++)
            buffer[i] = nextByte();

        status = sys::fs::file::write(file, etl::span<const uint8_t>(buffer, chunk));

        if(status != sys::fs::Status::SUCCESS)
        {
            exitCode = report(status, path);
            break;
        }

        size -= static_cast<uint32_t>(chunk);
    }

    status = sys::fs::file::close(file);

    if(status != sys::fs::Status::SUCCESS)
        exitCode = report(status, path);

    return exitCode;
}
