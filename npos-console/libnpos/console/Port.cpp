#include "Port.hpp"

using namespace npos;
using namespace npos::console;

Port::Port(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt& messageQueue,
    Terminal::ProgramStorageInt& programs, etl::string_view deviceName, Priority priority)
    : kernel::ipc::Port(name, stack, messageQueue, priority)
    , deviceName(deviceName)
    , terminal(*this, programs)
{
}

void Port::process()
{
    if(sys::dev::open(dev, deviceName) != sys::dev::Status::SUCCESS)
        return;

    if(not greetings.empty())
    {
        write(etl::span<const uint8_t>(reinterpret_cast<const uint8_t*>(greetings.data()), greetings.size()));
        write(etl::span<const uint8_t>(reinterpret_cast<const uint8_t*>("\r\n"), 2));
    }

    terminal.start();

    uint8_t input[INPUT_BUFFER_SIZE];
    readErrors = 0;

    while(readErrors < MAX_READ_ERRORS)
    {
        size_t bytesRead = 0;
        auto status = sys::dev::transciever::read(dev, INPUT_BUFFER_SIZE, input, bytesRead);

        if(status != sys::dev::Status::SUCCESS)
        {
            readErrors++;
            continue;
        }

        readErrors = 0;
        terminal.process(etl::span<const uint8_t>(input, bytesRead));
    }

    sys::dev::close(dev);
}

void Port::write(etl::span<const uint8_t> data)
{
    sys::dev::transciever::write(dev, data);
}
