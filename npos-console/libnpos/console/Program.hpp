#pragma once

/**
 * @file Program.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <cstddef>

#include <etl/string_view.h>

namespace npos::console
{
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

        // Args stay valid only during the call.
        virtual int start(etl::string_view args) = 0;

        inline etl::string_view getName() const { return name; }
        inline etl::string_view getDescription() const { return description; }
        inline void setHost(Host* host) { this->host = host; }

    protected:
        Host* host;

    private:
        etl::string_view name;
        etl::string_view description;
    };
}
