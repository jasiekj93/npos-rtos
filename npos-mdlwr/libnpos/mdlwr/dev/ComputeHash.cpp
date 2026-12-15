#include <libnpos/mdlwr/Api.hpp>
#include <libnpos/sys/dev/Api.hpp>
#include <libnpos/sys/fs/Api.hpp>

namespace npos::mdlwr::dev
{
    Status computeHash(etl::string_view hashName, etl::string_view path, sys::dev::Sha256& sha)
    {
        static constexpr size_t CHUNK_SIZE = 256;

        sys::dev::Device hash;
        auto devStatus = sys::dev::open(hash, hashName);

        if(devStatus != sys::dev::Status::SUCCESS)
            return fromDevStatus(devStatus);

        sys::fs::File file;
        size_t remaining = 0;
        auto fsStatus = sys::fs::file::open(file, path, sys::fs::Flag::READ_ONLY, &remaining);

        if(fsStatus != sys::fs::Status::SUCCESS)
        {
            sys::dev::close(hash);
            return fromFsStatus(fsStatus);
        }

        auto result = Status::SUCCESS;
        uint8_t buffer[CHUNK_SIZE];

        for(;;)
        {
            // Every chunk but the last one is accumulated, the last one (empty, for an empty file) ends the hash.
            auto chunk = (remaining > CHUNK_SIZE) ? CHUNK_SIZE : remaining;
            size_t filled = 0;

            while(filled < chunk and result == Status::SUCCESS)
            {
                size_t bytesRead = 0;
                fsStatus = sys::fs::file::read(file, etl::span<uint8_t>(buffer + filled, chunk - filled),
                    chunk - filled, bytesRead);

                if(fsStatus != sys::fs::Status::SUCCESS)
                    result = fromFsStatus(fsStatus);
                else if(bytesRead == 0)
                    result = Status::IO_ERROR;      // the file is shorter than it was at open
                else
                    filled += bytesRead;
            }

            if(result != Status::SUCCESS)
                break;

            if(remaining > CHUNK_SIZE)
            {
                devStatus = sys::dev::hash::accumulate(hash, etl::span<const uint8_t>(buffer, chunk));

                if(devStatus != sys::dev::Status::SUCCESS)
                {
                    result = fromDevStatus(devStatus);
                    break;
                }

                remaining -= chunk;
            }
            else
            {
                devStatus = sys::dev::hash::accumulateEnd(hash, etl::span<const uint8_t>(buffer, chunk), sha);

                if(devStatus != sys::dev::Status::SUCCESS)
                    result = fromDevStatus(devStatus);

                break;
            }
        }

        // The file and the device are closed after an error too, otherwise nobody could open them again.
        fsStatus = sys::fs::file::close(file);

        if(result == Status::SUCCESS and fsStatus != sys::fs::Status::SUCCESS)
            result = fromFsStatus(fsStatus);

        devStatus = sys::dev::close(hash);

        if(result == Status::SUCCESS and devStatus != sys::dev::Status::SUCCESS)
            result = fromDevStatus(devStatus);

        return result;
    }
}
