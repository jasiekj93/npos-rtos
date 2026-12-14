#include "Port.hpp"

#include <libnpos/sys/dev/Api.hpp>

using namespace npos;
using namespace npos::console;

Port::Port(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt& messageQueue, etl::string_view deviceName, Priority priority)
    : kernel::ipc::Port(name, stack, messageQueue, priority)
    , deviceName(deviceName)
    , terminal()
{
}

void Port::process()
{
    if(sys::dev::open(dev, deviceName) != sys::dev::Status::SUCCESS)
        return;

    uint8_t inputBuffer[INPUT_BUFFER_SIZE];
    size_t bytesRead;

    while(true)
    {
        auto status = sys::dev::transciever::read(dev, INPUT_BUFFER_SIZE, inputBuffer, bytesRead);

        if(status != sys::dev::Status::SUCCESS)
        {
            if(++readErrors >= MAX_READ_ERRORS)
                return;
        }

        readErrors = 0;
        terminal.process(etl::span<const uint8_t>(inputBuffer, bytesRead));
    }
}

void Port::write(etl::span<const uint8_t> data)
{
    sys::dev::transciever::write(dev, data);
}