#pragma once

/**
 * @file Sha256sum.hpp
 * @author Adrian Szczepanski
 * @date 15-12-2026
 */

#include <libnpos/mdlwr/Program.hpp>

namespace npos::mdlwr::program
{
    /**
     * @brief sha256sum <file>... prints "<digest>  <file>" for every file, like the one of coreutils. The digest is
     * computed by the hash device. The exit code is 1 when any file failed, the others are printed anyway.
     */
    class Sha256sum : public Program
    {
    public:
        // The view has to outlive the program.
        explicit Sha256sum(etl::string_view hashName);

        int start(etl::string_view args) override;

    private:
        etl::string_view hashName;
    };
}
