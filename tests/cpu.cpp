#include "control.hpp"
#include "device.hpp"

#if __has_include(<catch2/catch_test_macros.hpp>)
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <array>
#include <cstdint>
#include <numeric>
#include <stdexcept>
#include <string_view>

namespace {
void load(Unit& unit, std::string_view program)
{
    unit.pram.truncate(0);
    unit.pram.write(program.data(), program.size(), 0);
}

template<class T>
T read(const Unit& unit, std::size_t offset)
{
    T value;
    REQUIRE(unit.lram.read(&value, sizeof(value), offset) == sizeof(value));
    return value;
}
}

TEST_CASE("Память сохраняет нулевые байты и учитывает смещение")
{
    Memory memory;
    REQUIRE(memory.write("abcd", 4, 0) == 4);
    memory.write("\0X", 2, 1);
    memory.write("e", 1, 10);
    char data[8]{};
    REQUIRE(memory.read(data, sizeof(data), 1) == 4);
    REQUIRE(std::string_view(data, 4) == std::string_view("\0Xde", 4));
    memory.truncate(2);
    REQUIRE(memory.read(data, sizeof(data), 2) == 0);
    memory.truncate(8);
    REQUIRE(memory.size() == 2);
}

TEST_CASE("Декодер отклоняет ошибочные инструкции")
{
    for (auto text : {"jmp(1)", "jn(-1)", "[u8:0]add(u8:1)", "[i7:0]not(u8:0)",
                      "[u8:0]not(u8:1,u8:2)", "[u8:0]bad(u8:1,u8:2)"}) {
        CAPTURE(text);
        REQUIRE_THROWS_AS(decode(text), std::invalid_argument);
    }
}

TEST_CASE("Векторное сложение записывает 100 сумм")
{
    Unit unit;
    std::array<std::uint8_t, 400> data{};
    std::iota(data.begin(), data.begin() + 200, 0);
    unit.lram.write(data.data(), data.size(), 0);
    load(unit, "[u16:200:400]add(u8:0, u8:100)");
    run(unit);
    for (int i = 0; i < 100; ++i)
        REQUIRE(read<std::uint16_t>(unit, 200 + 2 * i) == 100 + 2 * i);
}

TEST_CASE("Арифметика учитывает знак и тип результата")
{
    Unit unit;
    const std::int8_t data[8] = {-7, 2};
    unit.lram.write(data, sizeof(data), 0);
    load(unit, "[i8:2:3]mod(i8:0,i8:1) [i8:3:4]mul(i8:0,i8:1) [f32:4]div(i8:0,i8:1)");
    run(unit);
    REQUIRE(read<std::int8_t>(unit, 2) == 1);
    REQUIRE(read<std::int8_t>(unit, 3) == -14);
    REQUIRE(read<float>(unit, 4) == -3.5f);
    REQUIRE(unit.registers.negative);
    load(unit, "[u8:0:1]mul(i8:0,i8:1)");
    REQUIRE_THROWS_AS(run(unit), std::overflow_error);
    load(unit, "[u8:0:1]mod(u8:1,u8:0:1)");
    unit.lram.write("\0", 1, 0);
    REQUIRE_THROWS_AS(run(unit), std::domain_error);
}

TEST_CASE("Сдвиг выполняется до сужения результата")
{
    Unit unit;
    const std::uint16_t data[] = {256, 1, 8};
    unit.lram.write(data, sizeof(data), 0);
    load(unit, "[u8:0:1]shr(u16:0,u16:2)");
    run(unit);
    REQUIRE(read<std::uint8_t>(unit, 0) == 128);
    load(unit, "[u8:0:1]shl(u8:0,u16:4)");
    REQUIRE_THROWS_AS(run(unit), std::invalid_argument);
}

TEST_CASE("Переход зависит от нулевого флага")
{
    Unit unit;
    unit.lram.write("\2\1", 2, 0);
    load(unit, "[u8:0:1]sub(u8:0,u8:1) jnz(0)");
    step(unit);
    REQUIRE(unit.registers.pc == 1);
    step(unit);
    REQUIRE(unit.registers.pc == 0);
    run(unit, 2);
    REQUIRE(unit.registers.zero);
    REQUIRE(unit.registers.pc == 2);
    load(unit, "jmp(0)");
    REQUIRE_THROWS_AS(run(unit, 3), std::runtime_error);
}

TEST_CASE("Отмена сохраняет порядок других запусков")
{
    Device device(7);
    REQUIRE_FALSE(device.enqueue(7));
    for (auto id : {5, 0, 3, 0, 6})
        REQUIRE(device.enqueue(id));
    device.stop(0);
    for (auto id : {5, 3, 6})
        REQUIRE(runNext(device) == id);
    REQUIRE_FALSE(runNext(device));
    REQUIRE(device.enqueue(0));
    REQUIRE(runNext(device) == 0);
}
