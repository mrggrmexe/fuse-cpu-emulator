#include "filesystem.hpp"
#include "device.hpp"

#include <fuse.h>
#include <unistd.h>

#include <cerrno>
#include <charconv>
#include <cstdio>
#include <string_view>

namespace {
enum class Node { Root, Unit, Ctrl, Lram, Pram, Missing };

Device& device()
{
    return *static_cast<Device*>(fuse_get_context()->private_data);
}

Node lookup(std::string_view path)
{
    if (path == "/")
        return Node::Root;
    if (path == "/ctrl")
        return Node::Ctrl;

    constexpr std::string_view prefix = "/unit";
    if (path.substr(0, prefix.size()) != prefix)
        return Node::Missing;

    path.remove_prefix(prefix.size());
    const auto end = path.data() + path.size();
    std::size_t id;
    const auto result = std::from_chars(path.data(), end, id);
    if (result.ec != std::errc{} || id >= device().size())
        return Node::Missing;
    if (path.front() == '0' && result.ptr != path.data() + 1)
        return Node::Missing;

    const std::string_view tail(result.ptr, end - result.ptr);
    if (tail.empty())
        return Node::Unit;
    if (tail == "/lram")
        return Node::Lram;
    if (tail == "/pram")
        return Node::Pram;
    return Node::Missing;
}

int getattr(const char* path, struct stat* st, fuse_file_info*)
{
    const auto node = lookup(path);
    if (node == Node::Missing)
        return -ENOENT;

    const bool directory = node == Node::Root || node == Node::Unit;
    *st = {};
    st->st_mode = directory ? S_IFDIR | 0755 : S_IFREG | 0644;
    st->st_nlink = directory ? 2 : 1;
    if (node == Node::Root)
        st->st_nlink += device().size();
    st->st_uid = getuid();
    st->st_gid = getgid();
    return 0;
}

int readdir(const char* path, void* buffer, fuse_fill_dir_t fill, off_t,
            fuse_file_info*, fuse_readdir_flags)
{
    const auto node = lookup(path);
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
    operations.getattr = getattr;
    operations.readdir = readdir;
    return fuse_main(argc, argv, &operations, &device);
}
