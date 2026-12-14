#pragma once

/**
 * @file BackupStore.hpp
 * @author Adrian Szczepanski
 * @date 02-10-2026
 */

#include <libnpos/sys/dev/msg/BackupRegisters.hpp>
#include <libnpos/driver/Handler.hpp>
#include <libnpos/driver/hal/BackupRegisters.hpp>

namespace npos::driver::handler
{
    class BackupStore : public Handler
    {
    public:
        BackupStore(etl::string_view name, hal::BackupRegisters&);

        bool accepts(kernel::ipc::Message::Type) const override;

    protected:
        void process(kernel::ipc::Message&) override;
        bool initialize() override;
        void deinitialize() override;

        void backupRead(sys::dev::msg::BackupRegisters& request);
        void backupWrite(sys::dev::msg::BackupRegisters& request);

    private:
        hal::BackupRegisters& backupRegisters;
    };
}
