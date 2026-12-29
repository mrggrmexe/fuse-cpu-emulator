#pragma once

#include "decoder.hpp"

#include <cstddef>
#include <optional>

class Device;
struct Unit;

inline constexpr std::size_t defaultMaxSteps = 1'000'000;

void step(Unit& unit, const Program& program);
void step(Unit& unit);
void run(Unit& unit, std::size_t maxSteps = defaultMaxSteps);
std::optional<std::size_t> runNext(Device& device, std::size_t maxSteps = defaultMaxSteps);
