#pragma once

/**
 * @file Registry.hpp
 * @author Adrian Szczepanski
 * @date 10-12-2026
 */

#include <etl/string.h>
#include <etl/string_view.h>
#include <etl/vector.h>

#include <libnpos/kernel/ipc/Oid.hpp>
#include <libnpos/sys/Path.hpp>
#include <libnpos/sys/lookup/msg/Type.hpp>
#include <libnpos/sys/lookup/msg/Status.hpp>

namespace npos::sys::lookup
{
    /**
     * @brief Names of devices and mount paths of filesystems with the Oid of the port that owns each.
     * The names are copied, so the registering port does not have to keep them.
     */
    class Registry
    {
    public:
        struct Entry
        {
            msg::Kind kind = msg::Kind::DEVICE;
            Path name;
            kernel::ipc::Oid oid = kernel::ipc::NULL_OID;
        };

        using EntryStorageInt = etl::ivector<Entry>;

        template<size_t N>
        using EntryStorage = etl::vector<Entry, N>;

        explicit Registry(EntryStorageInt& entries);

        /**
         * @brief Adds a device name or a mount path.
         * A path has to start with '/' and can't end with it, only the root path "/" is a single '/'.
         *
         * @return SUCCESS, INVALID_NAME, ALREADY_EXISTS (the same kind and name) or NO_MEMORY.
         */
        msg::Status add(msg::Kind kind, etl::string_view name, kernel::ipc::Oid oid);

        // The device with exactly this name, null when there is none.
        const Entry* findDevice(etl::string_view name) const;

        /**
         * @brief The mount path that is the longest one covering the path: the path itself or one of its parent
         * directories ("/ram" covers "/ram" and "/ram/a", but not "/ramdisk"). Null when no path covers it.
         */
        const Entry* findPath(etl::string_view path) const;

        // The first name the port registered: a device name before a mount path. Null when it registered none.
        const Entry* findName(kernel::ipc::PortId port) const;

        // How many characters of a path the mount path takes: its length, 0 for the root "/".
        static size_t getConsumedLength(const Entry& mountPath);

        inline size_t size() const { return entries.size(); }

    protected:
        static bool isValid(msg::Kind kind, etl::string_view name);
        static bool covers(etl::string_view mountPath, etl::string_view path);

    private:
        EntryStorageInt& entries;
    };
}
