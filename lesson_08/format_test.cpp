#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <ostream>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>

#include "format.h"

namespace {
struct Point {
    int x;
    int y;
};

std::ostream& operator<<(std::ostream& out, const Point& point) {
    return out << '(' << point.x << ", " << point.y << ')';
}

struct NonCopyable {
    explicit NonCopyable(int number) : value(number) {}
    NonCopyable(const NonCopyable&) = delete;
    NonCopyable& operator=(const NonCopyable&) = delete;

    int value;
};

std::ostream& operator<<(std::ostream& out, const NonCopyable& value) {
    return out << value.value;
}

struct MutableValue {
    int value;
};

std::ostream& operator<<(std::ostream& out, MutableValue& value) {
    return out << value.value;
}

struct TemporaryValue {
    int value;
};

std::ostream& operator<<(std::ostream& out, TemporaryValue&& value) {
    return out << value.value;
}

struct HexValue {
    int value;
};

std::ostream& operator<<(std::ostream& out, const HexValue& value) {
    return out << std::hex << std::showbase << value.value;
}

struct ThrowingValue {};

std::ostream& operator<<(std::ostream&, const ThrowingValue&) {
    throw std::logic_error("Cannot print value");
}

struct FailingValue {};

std::ostream& operator<<(std::ostream& out, const FailingValue&) {
    out.setstate(std::ios::failbit);
    return out;
}
}  // namespace

TEST(Format, ExampleFromHomework) {
    EXPECT_EQ(format("{1}+{1} = {0}", 2, "one"), "one+one = 2");
}

TEST(Format, EmptyAndLiteralPatterns) {
    EXPECT_EQ(format(""), "");
    EXPECT_EQ(format("plain text"), "plain text");
    EXPECT_EQ(format(" \tline one\nline two\r\n"),
              " \tline one\nline two\r\n");
    EXPECT_EQ(format("Привет, мир!"), "Привет, мир!");
}

TEST(Format, RepeatedReorderedAndAdjacentArguments) {
    EXPECT_EQ(format("{2}:{0}:{2}:{1}:{0}", "a", "b", "c"),
              "c:a:c:b:a");
    EXPECT_EQ(format("{1}{0}{1}{0}", "ab", "cd"), "cdabcdab");
    EXPECT_EQ(format("prefix {0} suffix", 42), "prefix 42 suffix");
}

TEST(Format, SupportsDifferentStreamableTypes) {
    const char* text = "hello";
    const std::string word = "world";
    EXPECT_EQ(format("{0} {1} {2} {3} {4} {5} {6}", -42, 2.5, true, false,
                     'X', text, word),
              "-42 2.5 1 0 X hello world");
    EXPECT_EQ(format("{0}", std::string_view("view")), "view");
}

TEST(Format, IntegerBoundaries) {
    EXPECT_EQ(format("{0} {1} {2}", std::numeric_limits<std::int64_t>::min(),
                     std::numeric_limits<std::int64_t>::max(),
                     std::numeric_limits<std::uint64_t>::max()),
              "-9223372036854775808 9223372036854775807 18446744073709551615");
}

TEST(Format, CustomStreamableType) {
    const Point point{3, -7};
    EXPECT_EQ(format("point = {0}, again {0}", point),
              "point = (3, -7), again (3, -7)");
    EXPECT_EQ(format("{0}", Point{0, 1}), "(0, 1)");
}

TEST(Format, DoesNotCopyArguments) {
    const NonCopyable value{42};
    EXPECT_EQ(format("{0} {0}", value), "42 42");
    EXPECT_EQ(format("{0}", NonCopyable{17}), "17");
}

TEST(Format, PreservesArgumentValueCategories) {
    MutableValue value{23};
    EXPECT_EQ(format("{0}", value), "23");
    EXPECT_EQ(format("{0}", TemporaryValue{17}), "17");
}

TEST(Format, StreamFlagsDoNotAffectOtherArguments) {
    EXPECT_EQ(format("{0} {1} {0}", HexValue{255}, 255), "0xff 255 0xff");
    EXPECT_EQ(format("{1} {0}", HexValue{16}, 16), "16 0x10");
}

TEST(Format, AllowsUnusedArguments) {
    EXPECT_EQ(format("text", 1, "unused"), "text");
    EXPECT_EQ(format("", 1), "");
    EXPECT_EQ(format("{2}", 10, 20, 30, 40), "30");
}

TEST(Format, SupportsMultiDigitIndices) {
    EXPECT_EQ(format("{10}:{0}:{11}:{9}:{1}", 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
                     10, 11),
              "10:0:11:9:1");
}

TEST(Format, AllowsLeadingZerosInIndices) {
    EXPECT_EQ(format("{0000}:{0001}:{00}", "a", "b"), "a:b:a");
    EXPECT_EQ(format("{" + std::string(1000, '0') + "1}", "a", "b"), "b");
}

TEST(Format, DoesNotInterpretBracesInsideArguments) {
    EXPECT_EQ(format("{0} {1} {0}", "{1}", "{{}}"), "{1} {{}} {1}");
    EXPECT_EQ(format("{0}", "}"), "}");
    EXPECT_EQ(format("{0}", "{"), "{");
}

TEST(Format, PreservesEmptyAndUnicodeArguments) {
    EXPECT_EQ(format("a{0}b{1}c", "", std::string{}), "abc");
    EXPECT_EQ(format("{0}, {1}!", "Привет", "мир"), "Привет, мир!");
    EXPECT_EQ(format("[{0}]", " \t\n"), "[ \t\n]");
}

TEST(Format, PreservesEmbeddedNullBytes) {
    const std::string pattern("a\0{0}b", 6);
    EXPECT_EQ(format(pattern, "x"), std::string("a\0xb", 4));
    const std::string value("x\0y", 3);
    EXPECT_EQ(format("[{0}]{0}", value), std::string("[x\0y]x\0y", 8));
    EXPECT_EQ(format(std::string_view(pattern.data(), 2)), std::string("a\0", 2));
}

TEST(Format, RejectsUnmatchedAndEscapedBraces) {
    for (const auto pattern : {"{", "}", "abc{", "abc}", "{0", "0}", "{}",
                               "{{", "}}", "{{0}}", "{0}}", "{{0}",
                               "{0}{", "{0}}text", "before } after"}) {
        EXPECT_THROW(format(pattern, 42), InvalidFormatError) << pattern;
    }
}

TEST(Format, RejectsNonDecimalAndNestedIndices) {
    for (const auto pattern : {"{-1}", "{+0}", "{ 0}", "{0 }", "{\t0}",
                               "{\n0}", "{a}", "{0a}", "{a0}", "{1.0}",
                               "{0x0}", "{1e0}", "{0:02}", "{0,1}",
                               "{0{0}}", "{{0}}", "{٠}", "{０}"}) {
        EXPECT_THROW(format(pattern, 42), InvalidFormatError) << pattern;
    }
    EXPECT_THROW(format(std::string("{0\0}", 4), 42), InvalidFormatError);
}

TEST(Format, RejectsMissingArguments) {
    EXPECT_THROW(format("{0}"), ArgumentIndexError);
    EXPECT_THROW(format("{1}", 42), ArgumentIndexError);
    EXPECT_THROW(format("{2}", 42, 43), ArgumentIndexError);
    EXPECT_THROW(format("{0} {1}", 42), ArgumentIndexError);
    EXPECT_THROW(format("{1000000}", 42), ArgumentIndexError);
}

TEST(Format, RejectsIndexOverflow) {
    const auto maximum = std::to_string(std::numeric_limits<std::size_t>::max());
    EXPECT_THROW(format("{" + maximum + "}", 42), ArgumentIndexError);
    EXPECT_THROW(format("{" + maximum + "0}", 42), ArgumentIndexError);
    EXPECT_THROW(format("{" + std::string(1000, '9') + "}", 42),
                 ArgumentIndexError);
}

TEST(Format, RejectsIndexThatWouldWrapToZero) {
    auto index = std::to_string(std::numeric_limits<std::size_t>::max());
    auto position = index.size();
    while (position > 0 && index[position - 1] == '9') {
        index[--position] = '0';
    }
    if (position == 0) {
        index.insert(index.begin(), '1');
    } else {
        ++index[position - 1];
    }
    EXPECT_THROW(format("{" + index + "}", 42), ArgumentIndexError);
}

TEST(Format, ErrorsCanBeCaughtThroughCustomBaseClass) {
    for (const auto pattern : {"{", "}", "{}", "{x}", "{1}"}) {
        try {
            format(pattern, 42);
            FAIL() << "Expected FormatError for " << pattern;
        } catch (const FormatError& error) {
            EXPECT_NE(std::string(error.what()), "");
        }
    }
}

TEST(Format, PropagatesExceptionsFromStreamOperators) {
    EXPECT_THROW(format("{0}", ThrowingValue{}), std::logic_error);
}

TEST(Format, ReportsStreamFailure) {
    EXPECT_THROW(format("{0}", FailingValue{}), FormatError);
}

TEST(Format, PreservesDestinationOnErrorAndWorksAfterwards) {
    std::string destination = "original";
    EXPECT_THROW(destination = format("{0} {", 42), InvalidFormatError);
    EXPECT_EQ(destination, "original");
    EXPECT_THROW(destination = format("{0} {1}", 42), ArgumentIndexError);
    EXPECT_EQ(destination, "original");
    EXPECT_THROW(destination = format("{0} {1}", 42, ThrowingValue{}),
                 std::logic_error);
    EXPECT_EQ(destination, "original");
    destination = format("{1}+{1} = {0}", 2, "one");
    EXPECT_EQ(destination, "one+one = 2");
}

TEST(Format, LargeLiteralAndRepeatedArgument) {
    const std::string literal(100000, 'x');
    EXPECT_EQ(format(literal), literal);
    std::string pattern;
    std::string expected;
    for (int i = 0; i < 2000; ++i) {
        pattern += "({0})";
        expected += "(42)";
    }
    EXPECT_EQ(format(pattern, 42), expected);
}

TEST(Format, RandomValidPatterns) {
    std::mt19937 generator(42);
    const std::array<int, 4> values{17, -23, 0, 4096};
    const std::array<std::string, 5> literals{"", "text", " \n\t", "123", "Привет"};
    for (int trial = 0; trial < 1000; ++trial) {
        std::string pattern;
        std::string expected;
        for (int part = 0; part < 20; ++part) {
            if (generator() % 2 == 0) {
                const auto& literal = literals[generator() % literals.size()];
                pattern += literal;
                expected += literal;
            } else {
                const auto index = generator() % values.size();
                pattern += "{" + std::string(generator() % 4, '0') +
                           std::to_string(index) + "}";
                expected += std::to_string(values[index]);
            }
        }
        EXPECT_EQ(format(pattern, values[0], values[1], values[2], values[3]),
                  expected)
            << "trial = " << trial << ", pattern = " << pattern;
    }
}
