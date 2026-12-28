#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

class Memory {
public:
    std::size_t size() const { return bytes_.size(); }
    std::size_t read(void* buffer, std::size_t count, std::size_t offset) const;
    std::size_t write(const void* buffer, std::size_t count, std::size_t offset);
    void truncate(std::size_t length);

private:
    std::vector<std::uint8_t> bytes_;
};
