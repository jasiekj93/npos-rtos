#include "Registry.hpp"

using namespace npos::sys::lookup;

namespace
{
    etl::string_view view(const Registry::Entry& entry)
    {
        return etl::string_view(entry.name.data(), entry.name.size());
    }
}

Registry::Registry(EntryStorageInt& entries)
    : entries(entries)
{
}

msg::Status Registry::add(msg::Kind kind, etl::string_view name, kernel::ipc::Oid oid)
{
    if(not isValid(kind, name))
        return msg::INVALID_NAME;

    for(const auto& entry : entries)
    {
        if(entry.kind == kind and view(entry) == name)
            return msg::ALREADY_EXISTS;
    }

    if(entries.full())
        return msg::NO_MEMORY;

    Entry entry;
    entry.kind = kind;
    entry.name.assign(name.begin(), name.end());
    entry.oid = oid;
    entries.push_back(entry);

    return msg::SUCCESS;
}

const Registry::Entry* Registry::findDevice(etl::string_view name) const
{
    for(const auto& entry : entries)
    {
        if(entry.kind == msg::Kind::DEVICE and view(entry) == name)
            return &entry;
    }

    return nullptr;
}

const Registry::Entry* Registry::findPath(etl::string_view path) const
{
    const Entry* longest = nullptr;

    for(const auto& entry : entries)
    {
        if(entry.kind != msg::Kind::PATH or not covers(view(entry), path))
            continue;

        if(longest == nullptr or entry.name.size() > longest->name.size())
            longest = &entry;
    }

    return longest;
}

const Registry::Entry* Registry::findName(kernel::ipc::PortId port) const
{
    const Entry* path = nullptr;

    for(const auto& entry : entries)
    {
        if(entry.oid.port != port)
            continue;

        if(entry.kind == msg::Kind::DEVICE)
            return &entry;

        if(path == nullptr)
            path = &entry;
    }

    return path;
}

size_t Registry::getConsumedLength(const Entry& mountPath)
{
    return mountPath.name.size() == 1 ? 0 : mountPath.name.size();
}

bool Registry::isValid(msg::Kind kind, etl::string_view name)
{
    if(name.empty() or name.size() > sys::MAX_PATH_LENGTH)
        return false;

    if(kind == msg::Kind::DEVICE)
        return true;

    return name.front() == '/' and (name.size() == 1 or name.back() != '/');
}

bool Registry::covers(etl::string_view mountPath, etl::string_view path)
{
    if(mountPath == "/")
        return not path.empty() and path.front() == '/';

    if(path.size() < mountPath.size() or path.substr(0, mountPath.size()) != mountPath)
        return false;

    // The mount path has to end at the end of a name in the path: "/ram" does not cover "/ramdisk".
    return path.size() == mountPath.size() or path[mountPath.size()] == '/';
}
