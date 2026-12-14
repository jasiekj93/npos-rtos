#include "LedHandler.hpp"

using namespace npos;
using namespace npos::driver;
using namespace npos::driver::handler;

LedHandler::LedHandler(etl::string_view name, Leds& leds)
    : Handler(name)
    , leds(leds)
{
}

bool LedHandler::accepts(kernel::ipc::Message::Type type) const
{
    return (type == sys::dev::msg::Type::LED); 
}

void LedHandler::process(kernel::ipc::Message& message)
{
    auto& request = static_cast<sys::dev::msg::Led&>(message);

    if(request.getId() >= leds.size())
        return void(request.setStatus(sys::dev::Status::INVALID_PARAMETER));

    if(request.getOperation() == sys::dev::msg::Led::Operation::ON)
        leds[request.getId()]->on();
    else if(request.getOperation() == sys::dev::msg::Led::Operation::OFF)
        leds[request.getId()]->off();
    else if(request.getOperation() == sys::dev::msg::Led::Operation::TOGGLE)
        leds[request.getId()]->toggle();
    else
        return void(request.setStatus(sys::dev::Status::INVALID_OPERATION));

    return void(request.setStatus(sys::dev::Status::SUCCESS));
}

bool LedHandler::initialize()
{
    return true;
}

void LedHandler::deinitialize()
{
}
