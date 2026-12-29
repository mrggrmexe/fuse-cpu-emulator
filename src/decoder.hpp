#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include <variant>
#include <vector>

enum class Opcode { Add, Sub, Mul, Div, Mod, And, Or, Xor, Not, Shl, Shr };
enum class DataType { I8, U8, I16, U16, I32, U32, F32 };

struct Operand {
    DataType type;
    std::ptrdiff_t begin;
    std::optional<std::ptrdiff_t> end;
};

struct Operation {
    Opcode opcode;
    Operand output;
    Operand left;
    std::optional<Operand> right;
};

enum class Condition { Always, Zero, Nonzero, Negative, Nonnegative };

struct Jump {
    Condition condition;
    std::size_t target;
};

using Instruction = std::variant<Operation, Jump>;
using Program = std::vector<Instruction>;

Program decode(std::string_view program);
