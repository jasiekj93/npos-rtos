#pragma once

/**
 * @file HashProcessor.hpp
 * @author Adrian Szczepanski
 * @date 01-10-2026
 */

#include <libnpos/sys/dev/msg/Hash.hpp>
#include <libnpos/driver/Handler.hpp>
#include <libnpos/driver/hal/Hash.hpp>

namespace npos::driver::handler
{
    class HashProcessor : public Handler
    {
    public:
        HashProcessor(etl::string_view name, hal::Hash& hash);

        bool accepts(kernel::ipc::Message::Type) const override;

    protected:
        void process(kernel::ipc::Message&) override;
        bool initialize() override;
        void deinitialize() override;

        void onInterrupt(Interrupt&, sys::dev::msg::Hash&);

    private:
        hal::Hash& hash;
    };
}
