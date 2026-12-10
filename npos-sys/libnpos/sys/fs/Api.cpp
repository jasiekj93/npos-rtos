#include "Api.hpp"

#include <libnpos/sys/fs/msg/file/Open.hpp>

namespace npos::sys::fs
{
    namespace file
    {
        void open(etl::string_view name, Flags flags)
        {
            msg::file::Open message(name, flags);
        }
    }
}