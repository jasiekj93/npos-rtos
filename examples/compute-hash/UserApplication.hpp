#pragma once

/**
 * @file UserApplication.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <cstdio>

#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/sys/dev/Api.hpp>

class UserApplication : public npos::kernel::ipc::PortStatic<4096, 0>
{
public:
    UserApplication(etl::string_view hashName) 
        : npos::kernel::ipc::PortStatic<4096, 0>("client", 3)
        , hashName(hashName) 
        {}

    void process() override
    {
        std::printf("User: opening device: %s\r\n", hashName.data());
        npos::sys::dev::Device device;
        auto status = npos::sys::dev::open(device, hashName);

        if(status != npos::sys::dev::Status::SUCCESS)
        {
            std::printf("User: failed to open device: %s\r\n", hashName.data());
            exit(1);
        }

        std::printf("User: device opened successfully: %s\r\n", hashName.data());

        npos::sys::dev::Sha256 output;

        uint8_t data[4][256];
        for(auto i = 0; i < 3; i++)
        {
            std::printf("User: accumulating data block %d\r\n", i);
            status = npos::sys::dev::hash::accumulate(device, data[i]);

            if(status != npos::sys::dev::Status::SUCCESS)
            {
                std::printf("User: failed to accumulate data block %d\r\n", i);
                exit(1);
            }
        }

        std::printf("User: finalizing hash with last data block\r\n");
        status = npos::sys::dev::hash::accumulateEnd(device, data[3], output);

        if(status != npos::sys::dev::Status::SUCCESS)
        {
            std::printf("User: failed to finalize hash\r\n");
            exit(1);
        }

        std::printf("User: hash computation completed successfully. Closing device.\r\n");

        status = npos::sys::dev::close(device);
        if(status != npos::sys::dev::Status::SUCCESS)
        {
            std::printf("User: failed to close device: %s\r\n", hashName.data());
            exit(1);
        }

        std::printf("User: hash output: ");
        for(auto& byte : output)
        {
            std::printf("%02x", byte);
        }
        std::printf("\r\n");
        exit(0);
    }

private:
    etl::string_view hashName;
};