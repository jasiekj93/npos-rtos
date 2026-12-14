#pragma once

/**
 * @file Pwd.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    class Pwd : public Program
    {
    public:
        explicit Pwd(Api& api);

        void start(Host& host, etl::string_view) override;
        void handleResponse(kernel::ipc::Message&) override;
    };
}
