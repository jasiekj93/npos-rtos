#pragma once

/**
 * @file Cat.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <etl/span.h>
#include <etl/string.h>

#include <libnpos/console/Program.hpp>
#include <libnpos/console/utils/Text.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::console::program
{
    class Cat : public Program
    {
    public:
        explicit Cat();

        int start(etl::string_view args) override;

    protected:
        int report(sys::fs::Status status, etl::string_view path);
    };
}
