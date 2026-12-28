#include "control.hpp"
#include "arithmetic.hpp"
#include "device.hpp"

#include <stdexcept>
#include <string>

namespace {
bool matches(Condition condition, const Registers& registers)
{
    switch (condition) {
    case Condition::Always:      return true;
    case Condition::Zero:        return registers.zero;
    case Condition::Nonzero:     return !registers.zero;
    case Condition::Negative:    return registers.negative;
    case Condition::Nonnegative: return !registers.negative;
    }
    throw std::invalid_argument("Условие");
}
}

void step(Unit& unit, const Program& program)
{
    auto& registers = unit.registers;
    const auto& instruction = program.at(registers.pc);
    if (const auto* jump = std::get_if<Jump>(&instruction)) {
        registers.pc = matches(jump->condition, registers) ? jump->target : registers.pc + 1;
        return;
    }

    executeArithmetic(unit, std::get<Operation>(instruction));
    ++registers.pc;
}

void run(Unit& unit, std::size_t maxSteps)
{
    unit.registers = {};
    std::string source(unit.pram.size(), '\0');
    unit.pram.read(source.data(), source.size(), 0);
    const auto program = decode(source);

    while (unit.registers.pc < program.size()) {
        if (maxSteps == 0)
            throw std::runtime_error("Превышен лимит инструкций");
        step(unit, program);
        --maxSteps;
    }
}

std::optional<std::size_t> runNext(Device& device, std::size_t maxSteps)
{
    const auto id = device.dequeue();
    if (id)
        run(device.unit(*id), maxSteps);
    return id;
}
