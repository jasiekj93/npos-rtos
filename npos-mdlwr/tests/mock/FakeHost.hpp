#pragma once

/**
 * @file FakeHost.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <etl/string.h>

#include <libnpos/console/Program.hpp>

namespace mock
{
    // Program::Host that remembers what was printed and keeps a working directory.
    class FakeHost : public npos::console::Program::Host
    {
    public:
        void print(etl::string_view text) override
        {
            output.append(text.data(), text.size());
        }

        etl::string_view getWorkingDirectory() const override
        {
            return etl::string_view(cwd.c_str(), cwd.size());
        }

        bool setWorkingDirectory(etl::string_view path) override
        {
            cwd.assign(path.data(), path.size());
            return true;
        }

        etl::string<2048> output;
        etl::string<64> cwd = "/";
    };
}
