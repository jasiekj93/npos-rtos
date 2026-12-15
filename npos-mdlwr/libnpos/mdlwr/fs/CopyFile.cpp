#include <libnpos/mdlwr/Api.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::mdlwr::fs::file
{
    Status copy(etl::string_view oldPath, etl::string_view newPath)
    {
        static constexpr size_t BUFFER_SIZE = 256;

        sys::fs::File oldFile;
        sys::fs::File newFile;
        size_t remaining = 0;

        auto status = sys::fs::file::open(oldFile, oldPath, sys::fs::Flag::READ_ONLY, &remaining);

        if(status != sys::fs::Status::SUCCESS)
            return fromFsStatus(status);

        // EXCLUSIVE: a file that exists is never replaced, also when it is the old file (a copy onto itself).
        status = sys::fs::file::open(newFile, newPath,
            sys::fs::Flag::WRITE_ONLY | sys::fs::Flag::CREATE | sys::fs::Flag::EXCLUSIVE);

        if(status != sys::fs::Status::SUCCESS)
        {
            sys::fs::file::close(oldFile);
            return fromFsStatus(status);
        }

        auto result = Status::SUCCESS;
        uint8_t buffer[BUFFER_SIZE];

        while(remaining > 0 and result == Status::SUCCESS)
        {
            auto chunk = (remaining < BUFFER_SIZE) ? remaining : BUFFER_SIZE;
            size_t bytesRead = 0;

            status = sys::fs::file::read(oldFile, etl::span<uint8_t>(buffer, chunk), chunk, bytesRead);

            if(status != sys::fs::Status::SUCCESS)
            {
                result = fromFsStatus(status);
                break;
            }

            // The file is shorter than it was at open: a copy that ends here would be taken for the whole.
            if(bytesRead == 0)
            {
                result = Status::IO_ERROR;
                break;
            }

            status = sys::fs::file::write(newFile, etl::span<const uint8_t>(buffer, bytesRead));

            if(status != sys::fs::Status::SUCCESS)
            {
                result = fromFsStatus(status);
                break;
            }

            remaining -= bytesRead;
        }

        // The filesystem writes the last data when the new file is closed, so its status counts.
        status = sys::fs::file::close(newFile);

        if(result == Status::SUCCESS and status != sys::fs::Status::SUCCESS)
            result = fromFsStatus(status);

        status = sys::fs::file::close(oldFile);

        if(result == Status::SUCCESS and status != sys::fs::Status::SUCCESS)
            result = fromFsStatus(status);

        // The new file was made here (EXCLUSIVE), so a half of it is not left.
        if(result != Status::SUCCESS)
            sys::fs::file::remove(newPath);

        return result;
    }
}
