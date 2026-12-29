#include "decoder.hpp"

#include <charconv>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace {
const std::unordered_map<std::string_view, Opcode> operations{
    {"add", Opcode::Add}, {"sub", Opcode::Sub}, {"mul", Opcode::Mul},
    {"div", Opcode::Div}, {"mod", Opcode::Mod},
    {"and", Opcode::And}, {"or", Opcode::Or}, {"xor", Opcode::Xor},
    {"not", Opcode::Not}, {"shl", Opcode::Shl}, {"shr", Opcode::Shr}
};

const std::unordered_map<std::string_view, Condition> jumps{
    {"jmp", Condition::Always}, {"jz", Condition::Zero}, {"jnz", Condition::Nonzero},
    {"jn", Condition::Negative}, {"jnn", Condition::Nonnegative}
};

const std::unordered_map<std::string_view, DataType> types{
    {"i8", DataType::I8}, {"u8", DataType::U8}, {"i16", DataType::I16},
    {"u16", DataType::U16}, {"i32", DataType::I32}, {"u32", DataType::U32},
    {"f32", DataType::F32}
};

std::string_view take(std::string_view& text, char delimiter)
{
    const auto pos = text.find(delimiter);
    if (pos == text.npos)
        throw std::invalid_argument("Синтаксис");

    const auto token = text.substr(0, pos);
    text.remove_prefix(pos + 1);
    return token;
}

std::ptrdiff_t offset(std::string_view text)
{
    if (text.size() > 1 && text.front() == '+' && text[1] != '-')
        text.remove_prefix(1);

    std::ptrdiff_t value;
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end)
        throw std::invalid_argument("Смещение");
    return value;
}

Operand operand(std::string_view text)
{
    const auto type = types.find(take(text, ':'));
    if (type == types.end())
        throw std::invalid_argument("Тип");

    if (text.find(':') == text.npos)
        return {type->second, offset(text), std::nullopt};

    const auto begin = offset(take(text, ':'));
    return {type->second, begin, offset(text)};
}
}

Program decode(std::string_view program)
{
    std::string compact;
    for (char c : program)
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n')
            compact += c;

    std::string_view text = compact;
    Program instructions;
    while (!text.empty()) {
        if (text.front() != '[') {
            const auto jump = jumps.find(take(text, '('));
            if (jump == jumps.end())
                throw std::invalid_argument("Переход");

            const auto address = take(text, ')');
            std::size_t target;
            const auto end = address.data() + address.size();
            const auto result = std::from_chars(address.data(), end, target);
            if (result.ec != std::errc{} || result.ptr != end)
                throw std::invalid_argument("Адрес");

            instructions.push_back(Jump{jump->second, target});
            continue;
        }

        text.remove_prefix(1);
        const auto output = operand(take(text, ']'));
        const auto op = operations.find(take(text, '('));
        if (op == operations.end())
            throw std::invalid_argument("Операция");

        auto inputs = take(text, ')');
        if (op->second == Opcode::Not) {
            instructions.push_back(Operation{Opcode::Not, output, operand(inputs), std::nullopt});
            continue;
        }
        const auto left = operand(take(inputs, ','));
        instructions.push_back(Operation{op->second, output, left, operand(inputs)});
    }
    for (const auto& instruction : instructions) {
        const auto* jump = std::get_if<Jump>(&instruction);
        if (jump && jump->target >= instructions.size())
            throw std::invalid_argument("Адрес");
    }
    return instructions;
}
