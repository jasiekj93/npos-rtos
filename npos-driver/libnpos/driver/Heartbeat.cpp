#include "Heartbeat.hpp"

#include <libnpos/sys/dev/Api.hpp>
#include <libnpos/sys/Sleep.hpp>

using namespace npos;
using namespace npos::driver;

Heartbeat::Heartbeat(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt& messageQueue,
        etl::string_view ledName, unsigned ledId, kernel::Tick interval, Priority priority)
    : kernel::ipc::Port(name, stack, messageQueue, priority)
    , ledName(ledName)
    , ledId(ledId)
    , interval(interval)
{
}

void Heartbeat::process()
{
    sys::dev::Device leds;

    if(sys::dev::open(leds, ledName) != sys::dev::Status::SUCCESS)
        return;

    while(sys::dev::led::toggle(leds, ledId) == sys::dev::Status::SUCCESS)
        sys::sleep(interval);

    sys::dev::close(leds);
}
