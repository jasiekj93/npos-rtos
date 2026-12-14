#pragma once

/**
 * @file UserApplication.hpp
 * @author Adrian Szczepanski
 * @date 14-12-2026
 */

#include <cstdio>

#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/sys/fs/Api.hpp>

class UserApplication : public npos::kernel::ipc::PortStatic<1024, 0>
{
public:
    UserApplication() : npos::kernel::ipc::PortStatic<1024, 0>("client", 3) {}

    void process() override
    {
        std::printf("User: creating new directory: hello\r\n");
        auto result = npos::sys::fs::dir::make("/hello");

        if(result != npos::sys::fs::Status::SUCCESS)
        {
            std::printf("User: failed to create directory: hello\r\n");
            exit(1);
        }

        std::printf("User: opening file: hello/world.txt for writing\r\n");
        npos::sys::fs::File file;
        result = npos::sys::fs::file::open(file, "/hello/world.txt", 
            npos::sys::fs::Flag::CREATE | npos::sys::fs::Flag::WRITE_ONLY);

        if(result != npos::sys::fs::Status::SUCCESS)
        {
            std::printf("User: failed to open file: hello/world.txt\r\n");
            exit(1);
        }

        std::printf("User: writing to file: hello/world.txt\r\n");
        etl::string_view data = "Hello, World!"; 
        etl::span<const uint8_t> spanData{ reinterpret_cast<const uint8_t*>(data.data()), data.size() };
        result = npos::sys::fs::file::write(file, spanData);

        if(result != npos::sys::fs::Status::SUCCESS)
        {
            std::printf("User: failed to write to file: hello/world.txt\r\n");
            exit(1);
        }

        std::printf("User: closing file: hello/world.txt\r\n");
        result = npos::sys::fs::file::close(file);

        if(result != npos::sys::fs::Status::SUCCESS)
        {
            std::printf("User: failed to close file: hello/world.txt\r\n");
            exit(1);
        }

        std::printf("User: opening file: hello/world.txt for reading\r\n");
        result = npos::sys::fs::file::open(file, "/hello/world.txt", npos::sys::fs::Flag::READ_ONLY);

        if(result != npos::sys::fs::Status::SUCCESS)
        {
            std::printf("User: failed to open file: hello/world.txt for reading\r\n");
            exit(1);
        }

        std::printf("User: reading from file: hello/world.txt\r\n");
        char buffer[64];
        etl::span<uint8_t> spanBuffer{ reinterpret_cast<uint8_t*>(buffer), sizeof(buffer) };
        size_t bytesRead = 0;

        result = npos::sys::fs::file::read(file, spanBuffer, sizeof(buffer), bytesRead);

        if(result != npos::sys::fs::Status::SUCCESS)
        {
            std::printf("User: failed to read from file: hello/world.txt\r\n");
            exit(1);
        }

        std::printf("User: closing file: hello/world.txt after reading\r\n");
        result = npos::sys::fs::file::close(file);

        if(result != npos::sys::fs::Status::SUCCESS)
        {
            std::printf("User: failed to close file: hello/world.txt after reading\r\n");
            exit(1);
        }

        std::printf("User: read %zu bytes from file: hello/world.txt\r\n", bytesRead);
        std::printf("User: content read: %.*s\r\n", static_cast<int>(bytesRead), buffer);
        exit(0);
    }
};