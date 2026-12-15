#include <libnpos/mdlwr/Api.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::mdlwr::fs::file
{
    Status write(etl::string_view pathToFile, etl::span<const uint8_t> input, bool append)
    {
        static constexpr size_t CHUNK_SIZE = 1024;

        sys::fs::File file;
        sys::fs::Flags flags = sys::fs::Flag::WRITE_ONLY | (append ? sys::fs::Flag::APPEND : sys::fs::Flag::TRUNCATE);

        auto status = sys::fs::file::open(file, pathToFile, flags);

        if(status != sys::fs::Status::SUCCESS)
            return fromFsStatus(status);

        auto result = Status::SUCCESS;
        size_t offset = 0;

        while(offset < input.size() and result == Status::SUCCESS)
        {
            auto chunk = (input.size() - offset < CHUNK_SIZE) ? input.size() - offset : CHUNK_SIZE;

            status = sys::fs::file::write(file, etl::span<const uint8_t>(input.data() + offset, chunk));

            if(status != sys::fs::Status::SUCCESS)
                result = fromFsStatus(status);
            else
                offset += chunk;
        }

        // The filesystem writes the last data when the file is closed, so its status counts. The first error is
        // the one that is reported.
        status = sys::fs::file::close(file);

        if(result == Status::SUCCESS and status != sys::fs::Status::SUCCESS)
            result = fromFsStatus(status);

        return result;
    }
}
