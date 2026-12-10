#pragma once

/**
 * @file Lookup.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/sys/lookup/Registry.hpp>
#include <libnpos/sys/lookup/msg/Register.hpp>
#include <libnpos/sys/lookup/msg/Find.hpp>

namespace npos::sys::lookup
{
    /**
     * @brief Port that keeps the names of devices and the mount paths of filesystems and finds the owner of a name.
     * It publishes its port in api::lookupPort when it starts. Give it the highest priority, so it starts before
     * the ports that register themselves in their process().
     */
    class Lookup : public kernel::ipc::Port
    {
    public:
        Lookup(etl::string_view name, etl::span<uint32_t> stack, MessageQueueInt&, Registry&, Priority priority = 0);

        void process() override;

        // Fills the output of one request. process() uses it, it is public so it can be tested without a scheduler.
        void handle(kernel::ipc::Message& message);

    private:
        void onRegister(msg::Register&);
        void onFind(msg::Find&);

        Registry& registry;
    };

    namespace detail
    {
        // The storage is the first base of LookupStatic, so it exists before the Lookup gets references to it.
        template<size_t STACK, size_t MESSAGE_QUEUE, size_t ENTRIES>
        struct LookupStorage
        {
            alignas(16) uint32_t stackStorage[STACK];
            kernel::ipc::Port::MessageQueue<MESSAGE_QUEUE> queueStorage;
            Registry::EntryStorage<ENTRIES> entryStorage;
            Registry registryStorage{entryStorage};
        };
    }

    template<size_t STACK, size_t MESSAGE_QUEUE, size_t ENTRIES>
    class LookupStatic : private detail::LookupStorage<STACK, MESSAGE_QUEUE, ENTRIES>, public Lookup
    {
    public:
        explicit LookupStatic(Priority priority = 0)
            : Lookup("lookup", etl::span<uint32_t>(this->stackStorage, STACK), this->queueStorage,
                this->registryStorage, priority)
        {
        }
    };
}
