#pragma once

/**
 * @file UartBuffered.hpp
 * @author Adrian Szczepanski
 * @date 18-12-2026
 */

#include <etl/array.h>
#include <etl/circular_buffer.h>

#include <libnpos/kernel/nps/Fiber.hpp>
#include <libnpos/sys/dev/msg/Transciever.hpp>
#include <libnpos/driver/Handler.hpp>
#include <libnpos/driver/hal/Uart.hpp>

namespace npos::driver::handler
{
    /**
     * @brief UART that receives all the time from the moment it is opened, on top of hal::UartInterrupt.
     *
     * The handler keeps a reception started in a chunk buffer. A fiber of the handler (add getFiber() to the
     * scheduler) waits for the events of the UART, moves the received bytes to a ring buffer and starts the next
     * reception at once, so the bytes are not lost while nobody reads. READ takes what is in the ring buffer and
     * never waits (it may return 0 bytes). WRITE waits for the end of the transmission, the reception goes on
     * meanwhile.
     *
     * The fiber is the only one that uses the interrupt handler of the UART, so it should have a priority higher
     * than the users of the device: the reception is started again when it runs.
     * When the ring buffer is full the oldest bytes are overwritten (and counted).
     */
    class UartBuffered : public Handler
    {
    public:
        using RxBufferInt = etl::icircular_buffer<uint8_t>;

        UartBuffered(etl::string_view name, hal::UartInterrupt&, RxBufferInt&, etl::span<uint8_t> chunk,
                     etl::span<uint32_t> stack, kernel::nps::Fiber::Priority priority);

        bool accepts(kernel::ipc::Message::Type) const override;

        inline kernel::nps::Fiber& getFiber() { return receiver; }

        // Bytes overwritten in the ring buffer because nobody read them, since the last open.
        inline size_t getDroppedBytes() const { return dropped; }

    protected:
        void process(kernel::ipc::Message&) override;
        bool initialize() override;
        void deinitialize() override;

    private:
        static void receiverEntry(void*);

        void receiverLoop();
        void onEvent(Interrupt::Code, Interrupt::Value);
        bool startReception();
        void store(size_t count);
        void read(sys::dev::msg::Transciever&);
        void write(sys::dev::msg::Transciever&);

        hal::UartInterrupt& uart;
        RxBufferInt& rx;
        etl::span<uint8_t> chunk;
        kernel::nps::Fiber receiver;

        Interrupt event;
        volatile bool opened = false;
        bool receiving = false;
        size_t dropped = 0;

        volatile bool transmitting = false;
        volatile bool transmitDone = false;
        sys::dev::Status transmitStatus = sys::dev::Status::DEVICE_ERROR;
    };

    template<size_t RX_BUFFER, size_t CHUNK, size_t STACK>
    class UartBufferedStatic : public UartBuffered
    {
    public:
        UartBufferedStatic(etl::string_view name, hal::UartInterrupt& uart, kernel::nps::Fiber::Priority priority = 0)
            : UartBuffered(name, uart, rxStorage, chunkStorage, stackStorage, priority)
        {
        }

    private:
        etl::circular_buffer<uint8_t, RX_BUFFER> rxStorage;
        etl::array<uint8_t, CHUNK> chunkStorage;
        alignas(16) uint32_t stackStorage[STACK];
    };
}
