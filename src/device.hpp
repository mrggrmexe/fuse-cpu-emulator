#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <queue>
#include <vector>

struct Registers {
    std::size_t pc = 0;
    bool zero = false;
    bool negative = false;
};

struct Unit {
    Registers registers;
    std::vector<std::uint8_t> lram; // Данные
    std::vector<std::uint8_t> pram; // Программа
};

class Device {
public:
    explicit Device(std::size_t count) : units_(count) {}

    std::size_t size() const { return units_.size(); }
    Unit& unit(std::size_t id) { return units_.at(id); }

    bool enqueue(std::size_t id)
    {
        if (id >= size())
            return false;

        ctrl_.push(id);
        return true;
    }

    std::optional<std::size_t> dequeue()
    {
        if (ctrl_.empty())
            return std::nullopt;

        const auto id = ctrl_.front();
        ctrl_.pop();
        return id;
    }

private:
    std::vector<Unit> units_;
    std::queue<std::size_t> ctrl_;
};
