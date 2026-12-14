#pragma once

/**
 * @file UserApplication.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <cstdio>

#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/sys/dev/Api.hpp>
#include <libnpos/sys/Sleep.hpp>

class UserApplication : public npos::kernel::ipc::PortStatic<1024, 0>
{
public:
    UserApplication(etl::string_view ledName) 
        : npos::kernel::ipc::PortStatic<1024, 0>("client", 3)
        , ledName(ledName) 
        {}

    void process() override
    {
        std::printf("User: opening device: %s\r\n", ledName.data());
        npos::sys::dev::Device device;
        auto status = npos::sys::dev::open(device, ledName);
        
        if(status != npos::sys::dev::Status::SUCCESS)
        {
            std::printf("User: failed to open device: %s\r\n", ledName.data());
            exit(1);
        }

        std::printf("User: device opened successfully: %s\r\n", ledName.data());
        
        for(auto i = 0; i < 3; i++)
        {
            for(auto j = 0; j < 2; j++)
            {
                status = npos::sys::dev::led::toggle(device, j);

                if(status != npos::sys::dev::Status::SUCCESS)
                    std::printf("User: failed to toggle led %d, iteration: %d\r\n", j, i + 1);
                else
                    std::printf("User: toggled led %d, iteration: %d\r\n", j, i + 1);
            }

            std::printf("User: sleeping before next iteration\r\n");
            npos::sys::sleep(500);
        }

        std::printf("User: closing device: %s\r\n", ledName.data());
        status = npos::sys::dev::close(device);

        if(status != npos::sys::dev::Status::SUCCESS)
            std::printf("User: failed to close device: %s\r\n", ledName.data());

        std::printf("User: finished blinking device: %s\r\n", ledName.data());
        exit(0);
    }

private:
    etl::string_view ledName;
};