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

            if(interruptHandler)
            {
                interruptHandler->code = Event::TRANSMIT_COMPLETE;
                interruptHandler->handled = true;
            }

            return true;
        }

        bool receiveIt(uint8_t* data, size_t size) override
        {
            if(not initialized)
                return false;

            if(verbose)

                std::cout << "Emulator: UartInterrupt receiveIt, size: " << size << std::endl;

            if(interruptHandler)
            {
                interruptHandler->code = Event::RECEIVE_COMPLETE;
                interruptHandler->value = size;
                interruptHandler->handled = true;
            }

            return true;
        }

        void setInterruptHandler(npos::driver::Interrupt* handler) override
        {
            interruptHandler = handler;
        }

        void clearInterruptHandler() override
        {
            interruptHandler = nullptr;
        }

        bool initialized = false;
        npos::driver::Interrupt* interruptHandler = nullptr;
        bool verbose;
    };
}
