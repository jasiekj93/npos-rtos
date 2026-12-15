#pragma once

/**
 * @file Program.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <cstddef>

#include <etl/string_view.h>

#include <libnpos/sys/Path.hpp>
#include <libnpos/sys/fs/Status.hpp>

namespace npos::console
{
    /**
     * @brief A command of the terminal. It runs to the end in start(), in the fiber of the port that owns the terminal,
     * and it waits for the filesystem and the devices with the blocking functions of sys::fs and sys::dev.
     * So it can't be run by anything that is not a port.
     */
    class Program 
    {
    public:
        class Host
        {
        public:
            virtual ~Host() = default;

            virtual void print(etl::string_view text) = 0;

            virtual etl::string_view getWorkingDirectory() const = 0;
            // Path must be absolute and normalized, see utils::text::resolve().
            virtual bool setWorkingDirectory(etl::string_view path) = 0;
        };

        Program(etl::string_view name, etl::string_view description)
            : name(name)
            , description(description)
        {
        }

        // Args stay valid only during the call. Returns the exit code: 0 on success.
        virtual int start(etl::string_view args) = 0;

        inline etl::string_view getName() const { return name; }
        inline etl::string_view getDescription() const { return description; }
        inline void setHost(Host* host) { this->host = host; }

    protected:
        // Makes the absolute path of an argument; prints "<program>: path too long" and returns false when it does not fit.
        bool resolve(etl::string_view argument, sys::Path& path);

        // "usage: <text>", returns 1.
        int usage(etl::string_view text);

        // "<program>: <path>: <what happened>", returns 1.
        int report(sys::fs::Status status, etl::string_view path);

        Host* host = nullptr;

    private:
        etl::string_view name;
        etl::string_view description;
    };
}
