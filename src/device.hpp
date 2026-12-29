#pragma once

#include "memory.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>
#include <vector>

struct Registers {
    std::size_t pc = 0;
    bool zero = false;
    bool negative = false;
};

struct Unit {
    std::atomic<bool> stopped{false};
    Registers registers;
    Memory lram; // Данные
    Memory pram; // Программа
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

        std::lock_guard lock(mutex_);
        ctrl_.push_back(id);
        return true;
    }

    std::optional<std::size_t> dequeue()
    {
        std::lock_guard lock(mutex_);
        if (ctrl_.empty())
            return std::nullopt;

        const auto id = ctrl_.front();
        ctrl_.pop_front();
        units_[id].stopped = false;
        return id;
    }

    void stop(std::size_t id)
    {
        std::lock_guard lock(mutex_);
        unit(id).stopped = true;
        ctrl_.erase(std::remove(ctrl_.begin(), ctrl_.end(), id), ctrl_.end());
    }

private:
    std::vector<Unit> units_;
    std::mutex mutex_;
    std::deque<std::size_t> ctrl_;
};
