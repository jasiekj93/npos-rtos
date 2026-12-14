#pragma once

/**
 * @file LedHandler.hpp
 * @author Adrian Szczepanski
 * @date 01-10-2026
 */

#include <etl/vector.h>

#include <libnpos/sys/dev/msg/Led.hpp>
#include <libnpos/driver/Handler.hpp>
#include <libnpos/driver/hal/Led.hpp>

namespace npos::driver::handler
{
    class LedHandler : public Handler
    {
    public:
        using Leds = etl::ivector<hal::Led*>;

        LedHandler(etl::string_view name, Leds& leds);

        bool accepts(kernel::ipc::Message::Type) const override;

    protected:
        void process(kernel::ipc::Message&) override;
        bool initialize() override;
        void deinitialize() override;

    private:
        Leds& leds;
    };
}
