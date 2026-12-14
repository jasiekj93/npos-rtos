#include "Heartbeat.hpp"

#include <libnpos/sys/dev/Api.hpp>
#include <libnpos/sys/Sleep.hpp>

using namespace npos;
using namespace npos::driver;

static void entry(void* arg)
{
    static_cast<Heartbeat*>(arg)->process();
}

Heartbeat::Heartbeat(etl::string_view name, etl::span<uint32_t> stack, etl::string_view ledName, 
        unsigned ledId, kernel::Tick interval, Priority priority)
    : kernel::nps::Fiber(name, stack, entry, this, priority)
    , ledName(ledName)
    , ledId(ledId)
    , interval(interval)
{
}

void Heartbeat::process()
{
    sys::dev::Device leds;
    auto status = sys::dev::open(leds, ledName);

    if(status != sys::dev::Status::SUCCESS)
        return;

    while(true)
    {
        status = sys::dev::led::toggle(leds, ledId);

        if(status != sys::dev::Status::SUCCESS)
            return;

        sys::sleep(interval);
    }
}
