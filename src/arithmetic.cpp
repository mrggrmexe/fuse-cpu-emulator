#include "arithmetic.hpp"
#include "decoder.hpp"
#include "device.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace {
template<class T>
double load(const Memory& memory, std::size_t offset)
{
    T value;
    memory.read(&value, sizeof(T), offset);
    return value;
}

template<class T>
void store(Unit& unit, std::size_t offset, double result)
{
    if (!std::isfinite(result) || result < std::numeric_limits<T>::lowest() ||
        result > std::numeric_limits<T>::max())
        throw std::overflow_error("Переполнение");

    const auto value = static_cast<T>(result);
    unit.lram.write(&value, sizeof(T), offset);
    unit.registers.zero = value == 0;
    unit.registers.negative = value < 0;
}

struct Format {
    std::size_t width;
    double (*read)(const Memory&, std::size_t);
    void (*write)(Unit&, std::size_t, double);
};

template<class T>
constexpr Format format{sizeof(T), load<T>, store<T>};

Format formatOf(DataType type)
{
    switch (type) {
    case DataType::I8:  return format<std::int8_t>;
    case DataType::U8:  return format<std::uint8_t>;
    case DataType::I16: return format<std::int16_t>;
    case DataType::U16: return format<std::uint16_t>;
    case DataType::I32: return format<std::int32_t>;
    case DataType::U32: return format<std::uint32_t>;
    case DataType::F32: return format<float>;
    }
    throw std::invalid_argument("Тип");
}

struct Range {
    Format format;
    std::size_t begin;
    std::size_t count;

    std::size_t offset(std::size_t i) const { return begin + i * format.width; }
};

Range range(const Operand& operand, std::ptrdiff_t size)
{
    const auto index = [size](std::ptrdiff_t pos) {
        return std::clamp(pos < 0 ? size + pos : pos, std::ptrdiff_t{0}, size);
    };
    const auto begin = index(operand.begin);
    const auto end = index(operand.end.value_or(size));
    const auto length = static_cast<std::size_t>(std::max(begin, end) - begin);
    const auto type = formatOf(operand.type);
    if (length % type.width)
        throw std::invalid_argument("Диапазон");

    return {type, static_cast<std::size_t>(begin), length / type.width};
}

double calculate(Opcode op, double a, double b)
{
    if ((op == Opcode::Div || op == Opcode::Mod) && b == 0)
        throw std::domain_error("Деление на ноль");

    switch (op) {
    case Opcode::Add: return a + b;
    case Opcode::Sub: return a - b;
    case Opcode::Mul: return a * b;
    case Opcode::Div: return a / b;
    case Opcode::Mod: { // Остаток
        const double r = std::fmod(a, b);
        return r != 0 && (r < 0) != (b < 0) ? r + b : r;
    }
    }
    throw std::invalid_argument("Операция");
}
}

void executeArithmetic(Unit& unit, const Instruction& instruction)
{
    const auto size = unit.lram.size();
    const auto out = range(instruction.output, size);
    const auto left = range(instruction.left, size);
    const auto right = range(instruction.right, size);
    const auto count = std::min({out.count, left.count, right.count});

    const bool floating = instruction.opcode == Opcode::Div ||
                          instruction.left.type == DataType::F32 ||
                          instruction.right.type == DataType::F32;
    if (count && floating && instruction.output.type != DataType::F32)
        throw std::invalid_argument("Тип результата");

    for (std::size_t i = 0; i < count; ++i) {
        const auto a = left.format.read(unit.lram, left.offset(i));
        const auto b = right.format.read(unit.lram, right.offset(i));
        out.format.write(unit, out.offset(i), calculate(instruction.opcode, a, b));
    }
}
