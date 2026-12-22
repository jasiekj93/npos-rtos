#pragma once

/**
 * @file InterconnectUart.hpp
 * @author Adrian Szczepanski
 * @date 23-10-2026
 */

#include <algorithm>
#include <cstring>
#include <deque>
#include <mutex>

#include <libnpos/driver/hal/Uart.hpp>

namespace npos::driver::emulator
{
    // Connect two UART endpoints for in-process communication.
    class InterconnectUart : public npos::driver::hal::UartInterrupt
    {
    public:
        bool init() override
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            initialized = true;
            return true;
        }

        void deinit() override
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            initialized = false;
            pendingData = nullptr;
            pendingSize = 0;
            receivedData.clear();
        }

        bool transmitIt(const uint8_t* data, size_t size) override
        {
            if(size > 0 and not data)
                return false;

            InterconnectUart* destination = nullptr;
            {
                std::lock_guard<std::mutex> lock(stateMutex);
                if(not initialized)
                    return false;
                destination = peer;
            }

            if(not destination or not destination->receiveBytes(data, size))
                return false;

            notifyInterrupt(Channel::TRANSMIT, Event::TRANSMIT_COMPLETE);
            return true;
        }

        bool receiveIt(uint8_t* data, size_t size) override
        {
            if(not data or size == 0)
                return false;

            bool complete = false;
            size_t received = 0;
            {
                std::lock_guard<std::mutex> lock(stateMutex);
                if(not initialized or pendingData)
                    return false;

                if(receivedData.empty())
                {
                    pendingData = data;
                    pendingSize = size;
                    return true;
                }

                received = copyReceivedData(data, size);
                complete = true;
            }

            if(complete)
                notifyInterrupt(Channel::RECEIVE, Event::RECEIVE_COMPLETE, received);

            return true;
        }

        void setInterruptHandler(npos::driver::Interrupt* handler, npos::driver::Channel channel = 0) override
        {
            std::lock_guard<std::mutex> lock(interruptMutex);
            if(channel < CHANNELS)
                interruptHandlers[channel] = handler;
        }

        void clearInterruptHandler(npos::driver::Channel channel = 0) override
        {
            std::lock_guard<std::mutex> lock(interruptMutex);
            if(channel < CHANNELS)
                interruptHandlers[channel] = nullptr;
        }

        void setPeer(InterconnectUart* peer)
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            this->peer = peer;
        }

        bool connect(InterconnectUart& other)
        {
            if(&other == this)
                return false;

            setPeer(&other);
            other.setPeer(this);
            return true;
        }

    private:
        bool receiveBytes(const uint8_t* data, size_t size)
        {
            bool complete = false;
            size_t received = 0;
            {
                std::lock_guard<std::mutex> lock(stateMutex);
                if(not initialized)
                    return false;

                if(size > 0)
                    receivedData.insert(receivedData.end(), data, data + size);

                if(pendingData and not receivedData.empty())
                {
                    received = copyReceivedData(pendingData, pendingSize);
                    pendingData = nullptr;
                    pendingSize = 0;
                    complete = true;
                }
            }

            if(complete)
                notifyInterrupt(Channel::RECEIVE, Event::RECEIVE_COMPLETE, received);

            return true;
        }

        size_t copyReceivedData(uint8_t* data, size_t size)
        {
            const auto count = std::min(size, receivedData.size());
            for(size_t i = 0; i < count; ++i)
            {
                data[i] = receivedData.front();
                receivedData.pop_front();
            }
            std::memset(data + count, 0, size - count);
            return count;
        }

        void notifyInterrupt(npos::driver::Channel channel, Event event, size_t value = 0)
        {
            std::lock_guard<std::mutex> lock(interruptMutex);
            auto* handler = interruptHandlers[channel];

            if(handler)
            {
                handler->code = event;
                handler->value = value;
                handler->handled = true;
            }
        }

        std::mutex stateMutex;
        std::mutex interruptMutex;
        InterconnectUart* peer = nullptr;
        bool initialized = false;
        uint8_t* pendingData = nullptr;
        size_t pendingSize = 0;
        std::deque<uint8_t> receivedData;
        static constexpr size_t CHANNELS = 2;
        npos::driver::Interrupt* interruptHandlers[CHANNELS] = {};
    };
}
