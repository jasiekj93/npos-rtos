#include "Port.hpp"

#include <libnpos/Version.hpp>
#include <libnpos/sys/Sleep.hpp>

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
        print(greetings);
        print("\r\n");
    }
    else
    {
        static constexpr size_t GREETING_SIZE = 128;

        etl::string<GREETING_SIZE> text("\r\nWelcome to npos ");
        VERSION.toString(text, true);
        text.append("\r\nType 'help' to list the available programs.\r\n");

        print(etl::string_view(text.data(), text.size()));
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

        // A device that does not wait for bytes (e.g. UartIntBuffered) answers at once, give the others the time
        if(bytesRead == 0)
            sys::sleep(1);
    }

    sys::dev::close(dev);
}

void Port::write(etl::span<const uint8_t> data)
{
    sys::dev::transciever::write(dev, data);
}

void Port::print(etl::string_view value)
{
    write(etl::span<const uint8_t>(reinterpret_cast<const uint8_t*>(value.data()), value.size()));
}
