#pragma once

/**
 * @file UartInterrupt.hpp
 * @author Adrian Szczepanski
 * @date 11-12-2026
 */

#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/sys/dev/msg/Transciever.hpp>
#include <libnpos/sys/dev/msg/Open.hpp>
#include <libnpos/sys/dev/msg/Close.hpp>
#include <libnpos/driver/hal/Uart.hpp>

namespace npos::driver
{
    class UartInterrupt : public kernel::ipc::Port
    {
    public:
        static constexpr kernel::ipc::ObjectId OBJECT_ID = 0;

        UartInterrupt(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt&, hal::UartInterrupt&, Priority);

        void process() override;

        void handle(kernel::ipc::Message&);

    protected:
        void onOpen(sys::dev::msg::Open&);
        void onClose(sys::dev::msg::Close&);
        void onTransciever(sys::dev::msg::Transciever&);
        void onInterrupt(Interrupt&, sys::dev::msg::Transciever&);

    private:
        hal::UartInterrupt& uart;
        kernel::ipc::PortId owner = kernel::ipc::NULL_PORT;
    };

    template<size_t STACK, size_t MESSAGE_QUEUE>
    class UartInterruptStatic : public UartInterrupt
    {
    public:
        UartInterruptStatic(etl::string_view name, hal::UartInterrupt& uart, Priority priority)
            : UartInterrupt(name, stackStorage, messageQueueStorage, uart, priority)
        {
        }

    private:
        alignas(16) uint32_t stackStorage[STACK];
        MessageQueue<MESSAGE_QUEUE> messageQueueStorage; 
    };
}