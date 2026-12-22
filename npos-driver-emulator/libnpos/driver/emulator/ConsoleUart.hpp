#pragma once

/**
 * @file ConsoleUart.hpp
 * @author Adrian Szczepanski
 * @date 13-10-2026
 */

#include <cstdio>
#include <cstring>
#include <cerrno>
#include <condition_variable>
#include <mutex>
#include <system_error>
#include <thread>
#include <atomic>

#include <poll.h>
#include <unistd.h>

#include <libnpos/driver/hal/Uart.hpp>

namespace npos::driver::emulator
{
    // Uart backed by stdin/stdout; input is received asynchronously on a reader thread.
    class ConsoleUart : public npos::driver::hal::UartInterrupt
    {
    public:
        ~ConsoleUart() override
        {
            deinit();
        }

        bool init() override
        {
            if(initialized)
                return true;

            stopReader = false;
            inputEnded = false;
            initialized = true;

            try
            {
                reader = std::thread(&ConsoleUart::readInput, this);
            }
            catch(const std::system_error&)
            {
                initialized = false;
                return false;
            }

            return true;
        }

        void deinit() override
        {
            {
                std::lock_guard<std::mutex> lock(stateMutex);
                initialized = false;
                pendingData = nullptr;
                pendingSize = 0;
                stopReader = true;
            }

            stateChanged.notify_all();

            if(reader.joinable())
                reader.join();
        }

        bool transmitIt(const uint8_t* data, size_t size) override 
        {
            if(not initialized)
                return false;

            std::fwrite(data, 1, size, stdout);
            std::fflush(stdout);

            notifyInterrupt(Channel::TRANSMIT, Event::TRANSMIT_COMPLETE);
            return true;
        }

        bool receiveIt(uint8_t* data, size_t size) override
        {
            std::lock_guard<std::mutex> lock(stateMutex);

            if(not initialized or inputEnded or pendingData or size == 0)
                return false;

            pendingData = data;
            pendingSize = size;
            stateChanged.notify_one();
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

        bool initialized = false;

    private:
        void readInput()
        {
            pollfd input{STDIN_FILENO, POLLIN, 0};

            while(not stopReader)
            {
                size_t received = 0;

                {
                    std::unique_lock<std::mutex> lock(stateMutex);
                    stateChanged.wait(lock, [this] { return stopReader or pendingData; });
                }

                if(stopReader)
                    break;

                auto result = ::poll(&input, 1, 50);

                if(stopReader)
                    break;

                if(result == 0)
                    continue;

                if(result < 0)
                {
                    if(errno == EINTR)
                        continue;

                    finishPending(Event::ERROR, true);
                    break;
                }

                if(not (input.revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL)))
                    continue;

                Event event = Event::ERROR;

                {
                    std::lock_guard<std::mutex> lock(stateMutex);

                    if(not pendingData)
                        continue;

                    if(input.revents & POLLNVAL)
                    {
                        inputEnded = true;
                        pendingData = nullptr;
                        pendingSize = 0;
                    }
                    else
                    {
                        received = ::read(STDIN_FILENO, pendingData, pendingSize);

                        if(received > 0)
                        {
                            std::memset(pendingData + received, 0, pendingSize - static_cast<size_t>(received));
                            event = Event::RECEIVE_COMPLETE;
                        }
                        else if(received == 0)
                            inputEnded = true;
                        else if(errno == EINTR or errno == EAGAIN or errno == EWOULDBLOCK)
                            continue;
                        else
                            inputEnded = true;

                        pendingData = nullptr;
                        pendingSize = 0;
                    }
                }

                notifyInterrupt(Channel::RECEIVE, event, received);
            }
        }

        void finishPending(Event event, bool endInput)
        {
            bool hasPending = false;

            {
                std::lock_guard<std::mutex> lock(stateMutex);
                inputEnded = endInput;
                hasPending = pendingData != nullptr;
                pendingData = nullptr;
                pendingSize = 0;
            }

            if(hasPending)
                notifyInterrupt(Channel::RECEIVE, event);
        }

        void notifyInterrupt(npos::driver::Channel channel, Event event, size_t received = 0)
        {
            std::lock_guard<std::mutex> lock(interruptMutex);
            auto* handler = interruptHandlers[channel];

            if(handler)
            {
                handler->code = event;
                handler->value = received;
                handler->handled = true;
            }
        }

        std::mutex stateMutex;
        std::condition_variable stateChanged;
        static constexpr size_t CHANNELS = 2;

        std::mutex interruptMutex;
        npos::driver::Interrupt* interruptHandlers[CHANNELS] = {};
        std::thread reader;
        std::atomic<bool> stopReader{false};
        bool inputEnded = false;
        uint8_t* pendingData = nullptr;
        size_t pendingSize = 0;
    };
}
