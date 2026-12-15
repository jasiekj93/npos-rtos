#include <libnpos/mdlwr/Api.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::mdlwr::fs::file
{
    Status read(etl::string_view pathToFile, etl::span<uint8_t> output, size_t& bytesRead)
    {
        static constexpr size_t CHUNK_SIZE = 1024;

        bytesRead = 0;

        sys::fs::File file;
        size_t size = 0;

        auto status = sys::fs::file::open(file, pathToFile, sys::fs::Flag::READ_ONLY, &size);

        if(status != sys::fs::Status::SUCCESS)
            return fromFsStatus(status);

        if(size > output.size())
        {
            sys::fs::file::close(file);
            return Status::INVALID_PARAMETER;
        }

        auto result = Status::SUCCESS;
        size_t offset = 0;

        while(offset < size and result == Status::SUCCESS)
        {
            auto chunk = (size - offset < CHUNK_SIZE) ? size - offset : CHUNK_SIZE;
            size_t chunkRead = 0;

            status = sys::fs::file::read(file, etl::span<uint8_t>(output.data() + offset, chunk), chunk, chunkRead);

            if(status != sys::fs::Status::SUCCESS)
                result = fromFsStatus(status);
            else if(chunkRead == 0)
                result = Status::IO_ERROR;      // the file is shorter than it was at open
            else
                offset += chunkRead;
        }

        // The first error is the one that is reported.
        status = sys::fs::file::close(file);

        if(result == Status::SUCCESS and status != sys::fs::Status::SUCCESS)
            result = fromFsStatus(status);

        if(result == Status::SUCCESS)
            bytesRead = offset;

        return result;
    }
}
