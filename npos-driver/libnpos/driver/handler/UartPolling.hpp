#pragma once

/**
 * @file UartPolling.hpp
 * @author Adrian Szczepanski
 * @date 02-10-2026
 */

#include <libnpos/sys/dev/msg/Transciever.hpp>
#include <libnpos/driver/Handler.hpp>
#include <libnpos/driver/hal/Uart.hpp>

namespace npos::driver::handler
{
    class UartPolling : public Handler
    {
    public:
        UartPolling(etl::string_view name, hal::UartPolling&);

        bool accepts(kernel::ipc::Message::Type) const override;

    protected:
        void process(kernel::ipc::Message&) override;
        bool initialize() override;
        void deinitialize() override;

        void read(sys::dev::msg::Transciever& request);
        void write(sys::dev::msg::Transciever& request);

    private:
        hal::UartPolling& uart;
    };
}
