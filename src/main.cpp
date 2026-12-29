#include "device.hpp"
#include "filesystem.hpp"

#include <charconv>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string_view>

int main(int argc, char* argv[])
{
    constexpr auto usage = "Использование: mycpu --units=N <точка монтирования> [опции FUSE]\n";
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        std::cout << usage;
        return EXIT_SUCCESS;
    }

    constexpr std::string_view prefix = "--units=";
    if (argc < 3 || std::string_view(argv[1]).substr(0, prefix.size()) != prefix) {
        std::cerr << usage;
        return EXIT_FAILURE;
    }

    const auto value = std::string_view(argv[1]).substr(prefix.size());
    const auto end = value.data() + value.size();
    std::size_t count;
    const auto result = std::from_chars(value.data(), end, count);
    if (result.ec != std::errc{} || result.ptr != end || count == 0) {
        std::cerr << usage;
        return EXIT_FAILURE;
    }

    try {
        Device device(count);
        argv[1] = argv[0];
        return mountDevice(device, argc - 1, argv + 1);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
