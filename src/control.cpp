#include "control.hpp"
#include "arithmetic.hpp"
#include "device.hpp"

#include <stdexcept>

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
