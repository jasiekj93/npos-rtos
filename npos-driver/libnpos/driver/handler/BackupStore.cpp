/**
 * @file BackupStore.cpp
 * @author Adrian Szczepanski
 * @date 02-10-2026
 */

#include "BackupStore.hpp"

using namespace npos;
using namespace npos::driver;
using namespace npos::driver::handler;

BackupStore::BackupStore(etl::string_view name, hal::BackupRegisters& backupRegisters)
    : Handler(name)
    , backupRegisters(backupRegisters)
{
}

bool BackupStore::accepts(kernel::ipc::Message::Type type) const
{
    return (type == sys::dev::msg::Type::BACKUP_REGISTERS);
}

void BackupStore::process(kernel::ipc::Message& message)
{
    auto& request = static_cast<sys::dev::msg::BackupRegisters&>(message);

    if(request.getRegister() >= hal::BackupRegisters::COUNT)
    {
        request.setStatus(sys::dev::Status::INVALID_PARAMETER);
        return;
    }

    if(request.getOperation() == sys::dev::msg::BackupRegisters::Operation::READ)
        backupRead(request);
    else if(request.getOperation() == sys::dev::msg::BackupRegisters::Operation::WRITE)
        backupWrite(request);
    else
        request.setStatus(sys::dev::Status::INVALID_OPERATION);
}

void BackupStore::backupRead(sys::dev::msg::BackupRegisters& request)
{
    request.setValue(backupRegisters.read(request.getRegister()));
    request.setStatus(sys::dev::Status::SUCCESS);
}

void BackupStore::backupWrite(sys::dev::msg::BackupRegisters& request)
{
    backupRegisters.write(request.getRegister(), request.getValue());
    request.setStatus(sys::dev::Status::SUCCESS);
}

bool BackupStore::initialize()
{
    backupRegisters.enableAccess();
    return true;
}

void BackupStore::deinitialize()
{
    backupRegisters.disableAccess();
}
