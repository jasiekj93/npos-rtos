#pragma once

/**
 * @file Mkdir.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <etl/string.h>

#include <libnpos/console/Program.hpp>
#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::console::program
{
    class Mkdir : public Program
    {
    public:
        explicit Mkdir(Api& api);

        void start(Host& terminal, etl::string_view args) override;
        void handleResponse(kernel::ipc::Message& message) override;

    private:
        Host* host = nullptr;
        bool waiting = false;
        etl::string<utils::text::MAX_PATH> path;
    };
}
