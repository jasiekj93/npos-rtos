#pragma once

/**
 * @file Api.hpp
 * @author Adrian Szczepanski
 * @date 29-09-2026
 */

#include <etl/span.h>
#include <etl/string_view.h>

#include <libnpos/sys/dev/Status.hpp>
#include <libnpos/sys/dev/Timestamp.hpp>
#include <libnpos/sys/dev/Sha.hpp>

namespace npos::sys::dev
{
    using Device = kernel::ipc::Oid;

    /**
     * @brief Opens a device with the specified path.
     * 
     * @param device The device object to open.
     * @param path The path to the device to open.
     * @return Status The status of the operation.
     */
    Status open(Device&, etl::string_view path);

    /**
     * @brief Closes the specified device.
     * 
     * @param device The device object to close.
     * @return Status The status of the operation.
     */
    Status close(Device&);

    namespace clock
    {
        /**
         * @brief Get the Time object of the specified device.
         * 
         * @param device The device object to get the time from.
         * @param timestamp The timestamp object to store the retrieved time.
         * @return Status The status of the operation.
         */
        Status getTime(Device&, Timestamp&);

        /**
         * @brief Set the Time object of the specified device.
         * 
         * @param device The device object to set the time for.
         * @param timestamp The timestamp object containing the time to set.
         * @return Status The status of the operation.
         */
        Status setTime(Device&, const Timestamp&);
    }

    namespace led
    {
        /**
         * @brief Turn on the specified LED of the device.
         * 
         * @param device The device object containing the LED.
         * @param ledId The ID of the LED to turn on.
         * @return Status The status of the operation.
         */
        Status on(Device&, unsigned ledId);
        /**
         * @brief Turn off the specified LED of the device.
         * 
         * @param device The device object containing the LED.
         * @param ledId The ID of the LED to turn off.
         * @return Status The status of the operation.
         */
        Status off(Device&, unsigned ledId);
        /**
         * @brief Toggle the specified LED of the device.
         * 
         * @param device The device object containing the LED.
         * @param ledId The ID of the LED to toggle.
         * @return Status The status of the operation.
         */
        Status toggle(Device&, unsigned ledId);
    }

    namespace hash
    {
        /**
         * @brief Compute the hash of the input data using the specified device.
         * 
         * @param device The device object to use for hash computation.
         * @param input The input data to hash.
         * @param output The output buffer to store the computed hash.
         * @return Status The status of the operation.
         */
        Status compute(Device&, etl::span<const uint8_t> input, etl::span<uint8_t> output);

        /**
         * @brief Accumulate input data for hash computation.
         * 
         * @param device The device object to use for hash accumulation.
         * @param input The input data to accumulate.
         * @return Status The status of the operation.
         */
        Status accumulate(Device&, etl::span<const uint8_t> input);

        /**
         * @brief Finalize the hash computation with the accumulated input data.
         * 
         * @param device The device object to use for hash computation.
         * @param input The input data to finalize the hash with.
         * @param output The output object to store the computed hash.
         * @return Status The status of the operation.
         */
        Status accumulateEnd(Device&, etl::span<const uint8_t> input, Sha256& output);
    }

    namespace backup
    {
        /**
         * @brief Read a value from the specified backup register of the device.
         * 
         * @param device The device object containing the backup register.
         * @param reg The register to read from.
         * @param output The variable to store the read value.
         * @return Status The status of the operation.
         */
        Status read(Device&, uint8_t reg, uint32_t& output);

        /**
         * @brief Write a value to the specified backup register of the device.
         * 
         * @param device The device object containing the backup register.
         * @param reg The register to write to.
         * @param input The value to write.
         * @return Status The status of the operation.
         */
        Status write(Device&, uint8_t reg, uint32_t input);
    }

    namespace transciever
    {
        /**
         * @brief Read data from the transceiver of the device.
         * 
         * @param device The device object containing the transceiver.
         * @param maxLength The maximum number of bytes to read.
         * @param output The buffer to store the read data.
         * @param bytesRead The actual number of bytes read.
         * @return Status The status of the operation.
         */
        Status read(Device&, size_t maxLength, etl::span<uint8_t> output, size_t& bytesRead);

        /**
         * @brief Write data to the transceiver of the device.
         * 
         * @param device The device object containing the transceiver.
         * @param input The data to write.
         * @return Status The status of the operation.
         */
        Status write(Device&, etl::span<const uint8_t> input);
    }
}
