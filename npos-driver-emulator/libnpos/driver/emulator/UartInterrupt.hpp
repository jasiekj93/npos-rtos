#pragma once

/**
 * @file UartInterrupt.hpp
 * @author Adrian Szczepanski
 * @date 02-10-2026
 */

#include <iostream>

#include <libnpos/driver/hal/Uart.hpp>

namespace npos::driver::emulator
{
    class UartInterrupt : public npos::driver::hal::UartInterrupt
    {
    public:
        explicit UartInterrupt(bool verbose = false) : verbose(verbose) {}

        bool init() override
        {
            initialized = true;
            return true;
        }

        void deinit() override
        {
        }

        bool transmitIt(const uint8_t* data, size_t size) override 
        {
            if(not initialized)
                return false;

            if(verbose)
                std::cout << "Emulator: UartInterrupt transmitIt, size: " << size << std::endl;

            notifyInterrupt(Channel::TRANSMIT, Event::TRANSMIT_COMPLETE);

            return true;
        }

        bool receiveIt(uint8_t* data, size_t size) override
        {
            if(not initialized)
                return false;

            if(verbose)

                std::cout << "Emulator: UartInterrupt receiveIt, size: " << size << std::endl;

            notifyInterrupt(Channel::RECEIVE, Event::RECEIVE_COMPLETE, size);

            return true;
        }

        void setInterruptHandler(npos::driver::Interrupt* handler, npos::driver::Channel channel = 0) override
        {
            if(channel < CHANNELS)
                interruptHandlers[channel] = handler;
        }

        void clearInterruptHandler(npos::driver::Channel channel = 0) override
        {
            if(channel < CHANNELS)
                interruptHandlers[channel] = nullptr;
        }

        bool initialized = false;
        bool verbose;

    private:
        static constexpr size_t CHANNELS = 2;

        void notifyInterrupt(npos::driver::Channel channel, Event event, size_t value = 0)
        {
            auto* handler = interruptHandlers[channel];

            if(handler)
            {
                handler->code = event;
                handler->value = value;
                handler->handled = true;
            }
        }

        npos::driver::Interrupt* interruptHandlers[CHANNELS] = {};
    };
}
