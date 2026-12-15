#pragma once

/**
 * @file Program.hpp
 * @author Adrian Szczepanski
 * @date 15-12-2026
 */

#include <libnpos/console/Program.hpp>
#include <libnpos/mdlwr/Status.hpp>

namespace npos::mdlwr
{
    /**
     * @brief Base of the programs that use the functions of the middleware: it reports their statuses and takes the
     * options off the arguments.
     */
    class Program : public console::Program
    {
    public:
        using console::Program::Program;

    protected:
        using console::Program::report;

        // "<program>: <path>: <what happened>", returns 1.
        int report(Status status, etl::string_view path);

        /**
         * @brief Takes the options ("-r", "-f", "-rf", "-r -f") off the front of the arguments, "--" ends them.
         * @param allowed letters of the options the program has
         * @param recursive set by 'r'
         * @param force set by 'f'
         * @return false (and a message printed) on an option that is not in `allowed`.
         */
        bool parseOptions(etl::string_view& arguments, etl::string_view allowed, bool& recursive, bool& force);
    };
}
