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
    bool isSigned;
    double (*read)(const Memory&, std::size_t);
    void (*write)(Unit&, std::size_t, double);
};

template<class T>
constexpr Format format{sizeof(T), std::numeric_limits<T>::is_signed, load<T>, store<T>};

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

bool isBitwise(Opcode op)
{
    return op == Opcode::And || op == Opcode::Or || op == Opcode::Xor ||
           op == Opcode::Not || op == Opcode::Shl || op == Opcode::Shr;
}

double bitwise(Opcode op, std::int64_t a, std::int64_t b, std::size_t width, Format output)
{
    const auto bits = output.width * 8;
    const auto limit = std::int64_t{1} << bits;
    const auto mask = static_cast<std::uint32_t>(limit - 1);
    auto value = static_cast<std::uint32_t>(a);
    const auto rhs = static_cast<std::uint32_t>(b);

    if ((op == Opcode::Shl || op == Opcode::Shr) && rhs >= bits)
        throw std::invalid_argument("Сдвиг");

    switch (op) {
    case Opcode::And: value &= rhs; break;
    case Opcode::Or:  value |= rhs; break;
    case Opcode::Xor: value ^= rhs; break;
    case Opcode::Not: value = ~value; break;
    case Opcode::Shl: value <<= rhs; break;
    case Opcode::Shr:
        value &= (std::uint64_t{1} << (width * 8)) - 1;
        value >>= rhs;
        break;
    default: throw std::invalid_argument("Операция");
    }

    value &= mask;
    return output.isSigned && value >= limit / 2 ? value - limit : value;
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
    default: throw std::invalid_argument("Операция");
    }
}
}

void executeArithmetic(Unit& unit, const Instruction& instruction)
{
    const bool unary = instruction.opcode == Opcode::Not;
    if (unary == instruction.right.has_value())
        throw std::invalid_argument("Операнды");

    const auto size = unit.lram.size();
    const auto out = range(instruction.output, size);
    const auto left = range(instruction.left, size);
    const auto right = instruction.right ? range(*instruction.right, size) : left;
    const auto count = std::min({out.count, left.count, right.count});

    const bool floating = instruction.left.type == DataType::F32 ||
                          (instruction.right && instruction.right->type == DataType::F32);
    const bool floatOutput = instruction.output.type == DataType::F32;
    const bool logical = isBitwise(instruction.opcode);
    if (logical && (floating || floatOutput))
        throw std::invalid_argument("Тип");
    if (count && (floating || instruction.opcode == Opcode::Div) && !floatOutput)
        throw std::invalid_argument("Тип результата");

    for (std::size_t i = 0; i < count; ++i) {
        const auto a = left.format.read(unit.lram, left.offset(i));
        const auto b = instruction.right ? right.format.read(unit.lram, right.offset(i)) : 0;
        const auto result = logical
            ? bitwise(instruction.opcode, a, b, left.format.width, out.format)
            : calculate(instruction.opcode, a, b);
        out.format.write(unit, out.offset(i), result);
    }
}
