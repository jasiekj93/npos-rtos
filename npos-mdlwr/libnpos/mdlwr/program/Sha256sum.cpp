#include "Sha256sum.hpp"

#include <etl/string.h>

#include <libnpos/console/utils/Text.hpp>
#include <libnpos/mdlwr/Api.hpp>

namespace npos::mdlwr::program
{
    Sha256sum::Sha256sum(etl::string_view hashName)
        : Program("sha256sum", "sha256sum <file>... - print the SHA-256 digest of files")
        , hashName(hashName)
    {
    }

    int Sha256sum::start(etl::string_view args)
    {
        if(not host)
            return 1;

        auto rest = console::utils::text::trim(args);

        if(rest.empty())
            return usage("sha256sum <file>...");

        int exitCode = 0;

        while(not rest.empty())
        {
            auto name = console::utils::text::token(rest);
            sys::Path path;

            if(not resolve(name, path))
            {
                exitCode = 1;
                continue;
            }

            auto location = etl::string_view(path.c_str(), path.size());
            sys::dev::Sha256 sha;
            auto status = dev::computeHash(hashName, location, sha);

            if(status != Status::SUCCESS)
            {
                exitCode = report(status, location);
                continue;
            }

            etl::string<2 * 32> digest;

            for(auto byte : sha)
                console::utils::text::appendHex(digest, byte);

            host->print(etl::string_view(digest.c_str(), digest.size()));
            host->print("  ");
            host->print(name);
            host->print("\r\n");
        }

        return exitCode;
    }
}
