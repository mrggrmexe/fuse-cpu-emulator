#include "filesystem.hpp"
#include "device.hpp"

#include <fuse.h>
#include <sys/xattr.h>
#include <unistd.h>

#include <cerrno>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <new>
#include <stdexcept>
#include <string_view>

namespace {
enum class Node { Root, Unit, Ctrl, Ram, Missing };

struct Entry {
    Node kind;
    Memory* memory = nullptr;
    Registers* registers = nullptr;

    int error() const
    {
        if (kind == Node::Missing)
            return -ENOENT;
        return kind == Node::Ctrl ? -EOPNOTSUPP : -EISDIR;
    }
};

Device& device()
{
    return *static_cast<Device*>(fuse_get_context()->private_data);
}

Entry lookup(std::string_view path)
{
    if (path == "/")
        return {Node::Root};
    if (path == "/ctrl")
        return {Node::Ctrl};

    constexpr std::string_view prefix = "/unit";
    if (path.substr(0, prefix.size()) != prefix)
        return {Node::Missing};

    path.remove_prefix(prefix.size());
    const auto end = path.data() + path.size();
    std::size_t id;
    const auto result = std::from_chars(path.data(), end, id);
    if (result.ec != std::errc{} || id >= device().size())
        return {Node::Missing};
    if (path.front() == '0' && result.ptr != path.data() + 1)
        return {Node::Missing};

    const std::string_view tail(result.ptr, end - result.ptr);
    auto& unit = device().unit(id);
    if (tail.empty())
        return {Node::Unit, nullptr, &unit.registers};
    if (tail == "/lram")
        return {Node::Ram, &unit.lram};
    if (tail == "/pram")
        return {Node::Ram, &unit.pram};
    return {Node::Missing};
}

int getattr(const char* path, struct stat* st, fuse_file_info*)
{
    const auto entry = lookup(path);
    const auto node = entry.kind;
    if (node == Node::Missing)
        return -ENOENT;

    const bool directory = node == Node::Root || node == Node::Unit;
    *st = {};
    st->st_mode = directory ? S_IFDIR | 0755 : S_IFREG | 0644;
    st->st_nlink = directory ? 2 : 1;
    if (node == Node::Root)
        st->st_nlink += device().size();
    if (entry.memory)
        st->st_size = entry.memory->size();
    st->st_uid = getuid();
    st->st_gid = getgid();
    return 0;
}

void* init(fuse_conn_info* connection, fuse_config* config)
{
    connection->want &= ~FUSE_CAP_ATOMIC_O_TRUNC;
    config->direct_io = 1;
    config->attr_timeout = 0;
    return &device();
}

// Память
int readFile(const char* path, char* buffer, std::size_t size, off_t offset, fuse_file_info*)
{
    if (offset < 0)
        return -EINVAL;
    const auto entry = lookup(path);
    if (!entry.memory)
        return entry.error();
    return entry.memory->read(buffer, size, offset);
}

int writeFile(const char* path, const char* buffer, std::size_t size, off_t offset, fuse_file_info*)
{
    if (offset < 0)
        return -EINVAL;
    const auto entry = lookup(path);
    if (!entry.memory)
        return entry.error();
    try {
        return entry.memory->write(buffer, size, offset);
    } catch (const std::length_error&) {
        return -EFBIG;
    } catch (const std::bad_alloc&) {
        return -ENOMEM;
    }
}

int truncateFile(const char* path, off_t length, fuse_file_info*)
{
    if (length < 0)
        return -EINVAL;
    const auto entry = lookup(path);
    if (entry.kind == Node::Ctrl)
        return 0;
    if (!entry.memory)
        return entry.error();
    entry.memory->truncate(length);
    return 0;
}

// Регистры
int copyAttribute(char* buffer, std::size_t size, std::string_view value)
{
    if (size) {
        if (size < value.size())
            return -ERANGE;
        std::memcpy(buffer, value.data(), value.size());
    }
    return value.size();
}

int listAttributes(const char* path, char* buffer, std::size_t size)
{
    constexpr char names[] = "user.pc\0user.zero\0user.negative";
    const auto entry = lookup(path);
    if (entry.kind == Node::Missing)
        return -ENOENT;
    return entry.registers ? copyAttribute(buffer, size, {names, sizeof(names)}) : 0;
}

int getAttribute(const char* path, const char* name, char* buffer, std::size_t size)
{
    const auto entry = lookup(path);
    if (!entry.registers)
        return entry.kind == Node::Missing ? -ENOENT : -ENODATA;

    const auto& regs = *entry.registers;
    const std::string_view key(name);
    if (key == "user.zero")
        return copyAttribute(buffer, size, regs.zero ? "1" : "0");
    if (key == "user.negative")
        return copyAttribute(buffer, size, regs.negative ? "1" : "0");
    if (key != "user.pc")
        return -ENODATA;

    char value[32];
    const auto end = std::to_chars(value, value + sizeof(value), regs.pc).ptr;
    return copyAttribute(buffer, size, {value, static_cast<std::size_t>(end - value)});
}

int setAttribute(const char* path, const char* name, const char* buffer, std::size_t size, int flags)
{
    const auto entry = lookup(path);
    if (entry.kind == Node::Missing)
        return -ENOENT;
    const std::string_view key(name);
    if (!entry.registers || (key != "user.pc" && key != "user.zero" && key != "user.negative"))
        return -EOPNOTSUPP;
    if (flags & XATTR_CREATE)
        return -EEXIST;
    if (!size)
        return -EINVAL;

    std::size_t value;
    const auto result = std::from_chars(buffer, buffer + size, value);
    if (result.ec != std::errc{} || result.ptr != buffer + size)
        return -EINVAL;

    auto& regs = *entry.registers;
    if (key == "user.pc")
        regs.pc = value;
    else if (value > 1)
        return -EINVAL;
    else if (key == "user.zero")
        regs.zero = value;
    else
        regs.negative = value;
    return 0;
}

int readdir(const char* path, void* buffer, fuse_fill_dir_t fill, off_t,
            fuse_file_info*, fuse_readdir_flags)
{
    const auto node = lookup(path).kind;
    if (node == Node::Missing)
        return -ENOENT;
    if (node != Node::Root && node != Node::Unit)
        return -ENOTDIR;

    const auto add = [&](const char* name) {
        return fill(buffer, name, nullptr, 0, {}) == 0;
    };
    if (!add(".") || !add(".."))
        return 0;

    if (node == Node::Unit) {
        if (add("lram"))
            add("pram");
    } else if (add("ctrl")) {
        for (std::size_t i = 0; i < device().size(); ++i) {
            char name[32];
            std::snprintf(name, sizeof(name), "unit%zu", i);
            if (!add(name))
                break;
        }
    }
    return 0;
}
}

int mountDevice(Device& device, int argc, char* argv[])
{
    fuse_operations operations{};
    operations.init = init;
    operations.read = readFile;
    operations.write = writeFile;
    operations.truncate = truncateFile;
    operations.listxattr = listAttributes;
    operations.getxattr = getAttribute;
    operations.setxattr = setAttribute;
    operations.getattr = getattr;
    operations.readdir = readdir;
    return fuse_main(argc, argv, &operations, &device);
}
