#pragma once

/**
 * @file UartInterrupt.hpp
 * @author Adrian Szczepanski
 * @date 11-12-2026
 */

#include <libnpos/sys/dev/msg/Transciever.hpp>
#include <libnpos/driver/Handler.hpp>
#include <libnpos/driver/hal/Uart.hpp>

namespace npos::driver::handler
{
    class UartInterrupt : public Handler
    {
    public:
        UartInterrupt(etl::string_view name, hal::UartInterrupt&);

        bool accepts(kernel::ipc::Message::Type) const override;

    protected:
        void process(kernel::ipc::Message&) override;
        bool initialize() override;
        void deinitialize() override;

        void onInterrupt(Interrupt&, sys::dev::msg::Transciever&);

    private:
        hal::UartInterrupt& uart;
    };
}