#include "memory.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

std::size_t Memory::read(void* buffer, std::size_t count, std::size_t offset) const
{
    if (offset >= size() || count == 0)
        return 0;

    count = std::min(count, size() - offset);
    std::memcpy(buffer, bytes_.data() + offset, count);
    return count;
}

std::size_t Memory::write(const void* buffer, std::size_t count, std::size_t offset)
{
    if (count == 0)
        return 0;

    offset = std::min(offset, size());
    if (count > bytes_.max_size() - offset)
        throw std::length_error("Переполнение");

    if (offset + count > size())
        bytes_.resize(offset + count);

    std::memcpy(bytes_.data() + offset, buffer, count);
    return count;
}

void Memory::truncate(std::size_t length)
{
    if (length < size())
        bytes_.resize(length);
}
