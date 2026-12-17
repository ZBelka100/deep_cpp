#include <gtest/gtest.h>

#include <cstdint>
#include <iomanip>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include "bigint.h"

namespace {
std::string str(const BigInt& value) {
    std::ostringstream stream;
    stream << value;
    return stream.str();
}
static_assert(std::is_nothrow_move_constructible_v<BigInt>);
static_assert(std::is_nothrow_move_assignable_v<BigInt>);
constexpr auto minimum = std::numeric_limits<std::int32_t>::min();
constexpr auto maximum = std::numeric_limits<std::int32_t>::max();
}  // namespace

TEST(BigIntConstruction, IntegersAndDefault) {
    EXPECT_EQ(str(BigInt()), "0");
    for (const std::int32_t value : {0, 1, -1, 10, -10, minimum, maximum}) {
        BigInt number = value;
        EXPECT_EQ(str(number), std::to_string(value));
    }
}

TEST(BigIntConstruction, NormalizesDecimalStrings) {
    const char* inputs[] = {"0", "-0", "+0", "000", "-000", "+000"};
    for (const auto input : inputs) {
        EXPECT_EQ(str(BigInt(input)), "0");
        EXPECT_EQ(BigInt(input), BigInt());
    }
    EXPECT_EQ(str(BigInt("+00123")), "123");
    EXPECT_EQ(str(BigInt("-00123")), "-123");
    const std::string large(10000, '9');
    EXPECT_EQ(str(BigInt(large)), large);
}

TEST(BigIntConstruction, RejectsInvalidStrings) {
    for (const auto input : {"", "+", "-", " 1", "1 ", "1.0", "1a", "++1",
                             "--1", "+-1", "0x10", "1\n"}) {
        EXPECT_THROW(BigInt{std::string(input)}, std::invalid_argument)
            << input;
    }
    EXPECT_THROW(BigInt(std::string("12\0"
                                    "3",
                                    4)),
                 std::invalid_argument);
}

TEST(BigIntArithmetic, CarriesBorrowsAndSigns) {
    const BigInt large("999999999999999999999999999999");
    const BigInt power("1000000000000000000000000000000");
    EXPECT_EQ(large + 1, power);
    EXPECT_EQ(power - 1, large);
    EXPECT_EQ(-large - 1, -power);
    EXPECT_EQ(-power + 1, -large);
    EXPECT_EQ(power + (-large), BigInt(1));
    EXPECT_EQ(large - power, BigInt(-1));
    EXPECT_EQ(large + (-large), BigInt());
    EXPECT_EQ(large - large, BigInt());
    EXPECT_EQ(-BigInt(), BigInt());
    EXPECT_EQ(-(-large), large);
    EXPECT_EQ(str(large), "999999999999999999999999999999");
}

TEST(BigIntArithmetic, Multiplication) {
    const BigInt a("12345678901234567890");
    const BigInt b("98765432109876543210");
    const BigInt expected("1219326311370217952237463801111263526900");
    EXPECT_EQ(a * b, expected);
    EXPECT_EQ((-a) * b, -expected);
    EXPECT_EQ(a * (-b), -expected);
    EXPECT_EQ((-a) * (-b), expected);
    EXPECT_EQ(a * 0, BigInt());
    EXPECT_EQ(BigInt() * (-a), BigInt());
    EXPECT_EQ(a * 1, a);
    EXPECT_EQ(a * -1, -a);
    EXPECT_EQ(BigInt("99999") * BigInt("99999"), BigInt("9999800001"));
    EXPECT_EQ(BigInt("10000000000") * BigInt("10000000000"),
              BigInt("100000000000000000000"));
}

TEST(BigIntArithmetic, Int32Boundaries) {
    EXPECT_EQ(str(BigInt(maximum) + maximum), "4294967294");
    EXPECT_EQ(str(BigInt(minimum) + minimum), "-4294967296");
    EXPECT_EQ(str(BigInt(maximum) - minimum), "4294967295");
    EXPECT_EQ(str(BigInt(minimum) - maximum), "-4294967295");
    EXPECT_EQ(str(-BigInt(minimum)), "2147483648");
    EXPECT_EQ(str(BigInt(minimum) * minimum), "4611686018427387904");
    EXPECT_EQ(str(BigInt(minimum) * maximum), "-4611686016279904256");
}

TEST(BigIntArithmetic, ThousandsOfDigits) {
    const std::string nines(2000, '9');
    const BigInt a(nines);
    EXPECT_EQ(str(a + 1), "1" + std::string(2000, '0'));
    EXPECT_EQ(str(BigInt("1" + std::string(2000, '0')) - 1), nines);
    EXPECT_EQ(str(a * a),
              std::string(1999, '9') + "8" + std::string(1999, '0') + "1");
}

TEST(BigIntArithmetic, Int32OnLeft) {
    const BigInt large("12345678901234567890");
    EXPECT_EQ(str(2 + large), "12345678901234567892");
    EXPECT_EQ(str(2 - large), "-12345678901234567888");
    EXPECT_EQ(str(2 * large), "24691357802469135780");
    EXPECT_EQ(0 + large, large);
    EXPECT_EQ(0 - large, -large);
    EXPECT_EQ(0 * large, BigInt());
    EXPECT_EQ(str(minimum + BigInt(maximum)), "-1");
    EXPECT_EQ(str(maximum - BigInt(minimum)), "4294967295");
    EXPECT_EQ(str(minimum * BigInt(minimum)), "4611686018427387904");
    EXPECT_EQ(str(large), "12345678901234567890");
}

TEST(BigIntComparison, AllRelationsAcrossSignsAndLengths) {
    const char* ordered[] = {
        "-999999999999999999999", "-100", "-99", "-1", "0", "1", "99", "100",
        "999999999999999999999"};
    for (std::size_t i = 0; i < 9; ++i) {
        for (std::size_t j = 0; j < 9; ++j) {
            const BigInt a(ordered[i]), b(ordered[j]);
            EXPECT_EQ(a == b, i == j);
            EXPECT_EQ(a != b, i != j);
            EXPECT_EQ(a < b, i < j);
            EXPECT_EQ(a <= b, i <= j);
            EXPECT_EQ(a > b, i > j);
            EXPECT_EQ(a >= b, i >= j);
        }
    }
}

TEST(BigIntOwnership, CopiesAreIndependentAndAssignmentReturnsReference) {
    BigInt original("-123456789012345678901234567890");
    const BigInt copy(original);
    BigInt assigned(5);
    EXPECT_EQ(&(assigned = original), &assigned);
    original = 42;
    EXPECT_EQ(copy, assigned);
    EXPECT_EQ(str(copy), "-123456789012345678901234567890");
    EXPECT_EQ(&(assigned = assigned), &assigned);
    EXPECT_EQ(assigned, copy);
    BigInt zero;
    assigned = zero;
    EXPECT_EQ(assigned, zero);
    BigInt zeroCopy(zero);
    EXPECT_EQ(zeroCopy, zero);
}

TEST(BigIntOwnership, MovesLeaveReusableZeroAndSupportSelfMove) {
    BigInt original("-123456789012345678901234567890");
    const BigInt expected(original);
    BigInt moved(std::move(original));
    EXPECT_EQ(moved, expected);
    EXPECT_EQ(original, BigInt());
    EXPECT_EQ(original + 3, BigInt(3));
    EXPECT_EQ(original * moved, BigInt());
    original = 7;
    EXPECT_EQ(&(original = std::move(moved)), &original);
    EXPECT_EQ(original, expected);
    EXPECT_EQ(str(moved), "0");
    moved = BigInt("999");
    EXPECT_EQ(moved, BigInt(999));
    BigInt& alias = original;
    original = std::move(alias);
    EXPECT_EQ(original, expected);
    BigInt zero;
    BigInt movedZero(std::move(zero));
    EXPECT_EQ(movedZero, BigInt());
    original = std::move(zero);
    EXPECT_EQ(original, BigInt());
}

TEST(BigIntStream, ChainingAndFormatting) {
    std::ostringstream stream;
    EXPECT_EQ(&(stream << BigInt(-42)), &stream);
    stream << ':' << BigInt() << ':' << BigInt("12345678901234567890");
    EXPECT_EQ(stream.str(), "-42:0:12345678901234567890");
    std::ostringstream formatted;
    formatted << std::setfill('_') << std::setw(6) << BigInt(-42);
    EXPECT_EQ(formatted.str(), "___-42");
}

TEST(BigIntArithmetic, MatchesInt64OracleForRandomInt32Operands) {
    std::mt19937 generator(42);
    std::uniform_int_distribution<std::int32_t> distribution(minimum, maximum);
    for (int i = 0; i < 5000; ++i) {
        const auto a = distribution(generator), b = distribution(generator);
        const BigInt left(a), right(b);
        const auto wide = static_cast<std::int64_t>(a);
        EXPECT_EQ(str(left + right), std::to_string(wide + b));
        EXPECT_EQ(str(left - right), std::to_string(wide - b));
        EXPECT_EQ(str(left * right), std::to_string(wide * b));
        EXPECT_EQ(str(a + right), std::to_string(wide + b));
        EXPECT_EQ(str(a - right), std::to_string(wide - b));
        EXPECT_EQ(str(a * right), std::to_string(wide * b));
        EXPECT_EQ(left + b, left + right);
        EXPECT_EQ(left - b, left - right);
        EXPECT_EQ(left * b, left * right);
        EXPECT_EQ(left < right, a < b);
        EXPECT_EQ(left == right, a == b);
    }
}

TEST(BigIntArithmetic, AssignmentExampleFromHomework) {
    BigInt a = 1;
    BigInt b("123456789012345678901234567890");
    BigInt c = a * b + 2;
    BigInt d;
    d = std::move(c);
    a = d + b;
    EXPECT_EQ(str(a), "246913578024691357802469135782");
}
