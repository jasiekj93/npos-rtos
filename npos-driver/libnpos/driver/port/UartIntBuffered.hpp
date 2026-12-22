#pragma once

/**
 * @file UartIntBuffered.hpp
 * @author Adrian Szczepanski
 * @date 18-12-2026
 */

#include <etl/queue.h>

#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/driver/Interrupt.hpp>
#include <libnpos/driver/hal/Uart.hpp>
#include <libnpos/sys/dev/msg/Open.hpp>
#include <libnpos/sys/dev/msg/Close.hpp>
#include <libnpos/sys/dev/msg/Transciever.hpp>

namespace npos::driver::port
{
    class UartIntBuffered : public kernel::ipc::Port
    {
    public:
        static constexpr size_t DEFAULT_RX_BUFFER_SIZE = 128;
        static constexpr size_t DEFAULT_RX_QUEUE_SIZE = 1024;

        using RxQueueInt = etl::iqueue<uint8_t>;
        using RxBufferInt = etl::span<uint8_t>;

        template<size_t SIZE>
        using RxQueue = etl::queue<uint8_t, SIZE>;

        template<size_t SIZE>
        using RxBuffer = etl::array<uint8_t, SIZE>;

        UartIntBuffered(etl::string_view name, hal::UartInterrupt&, etl::span<uint32_t> stack, MessageQueueInt&, Priority, RxQueueInt&, RxBufferInt);

        void process() override;

    protected:
        void processTransmitComplete();
        void processReceiveComplete();

        void handle(kernel::ipc::Message& message);
        void onOpen(sys::dev::msg::Open&);
        void onClose(sys::dev::msg::Close&);
        void onTransciever(sys::dev::msg::Transciever&);
        void onRead(sys::dev::msg::Transciever&);
        void onWrite(sys::dev::msg::Transciever&);

        bool startReceive();
        bool startTransmit();
        void close();

    private:
        hal::UartInterrupt& uart;
        kernel::ipc::PortId owner = kernel::ipc::NULL_PORT;
        Interrupt rxInterrupt;
        Interrupt txInterrupt;

        sys::dev::msg::Transciever* txRequest;
        sys::dev::msg::Close* closeRequest;

        RxBufferInt rxBuffer;
        RxQueueInt& rxQueue;
        bool receiving = false;
        bool transmitting = false;
        bool rxError = false;
    };

    template<size_t STACK, size_t MESSAGE_QUEUE, size_t RX_QUEUE = UartIntBuffered::DEFAULT_RX_QUEUE_SIZE,
        size_t RX_BUFFER = UartIntBuffered::DEFAULT_RX_BUFFER_SIZE>
    class UartIntBufferedStatic : public UartIntBuffered
    {
    public:
        UartIntBufferedStatic(etl::string_view name, hal::UartInterrupt& uart, Priority priority = 0)
            : UartIntBuffered(name, uart, stack, messageQueueStorage, priority, rxQueueStorage, rxBufferStorage)
        {
        }

    private:
        MessageQueue<MESSAGE_QUEUE> messageQueueStorage;
        RxQueue<RX_QUEUE> rxQueueStorage;
        RxBuffer<RX_BUFFER> rxBufferStorage;
        alignas(16) uint32_t stack[STACK];
    };
}