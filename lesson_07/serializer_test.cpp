#include <gtest/gtest.h>

#include <cstdint>
#include <iomanip>
#include <limits>
#include <random>
#include <sstream>
#include <streambuf>
#include <string>

#include "serializer.h"

namespace {
constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();

struct Data {
    std::uint64_t a;
    bool b;
    std::uint64_t c;

    template <class Archive>
    Error serialize(Archive& archive) {
        return archive(a, b, c);
    }
};

struct Empty {
    template <class Archive>
    Error serialize(Archive& archive) {
        return archive();
    }
};

struct Rejecting {
    template <class Archive>
    Error serialize(Archive&) {
        return Error::CorruptedArchive;
    }
};

class FailingBuffer : public std::streambuf {
   protected:
    std::streamsize xsputn(const char*, std::streamsize) override { return 0; }
    int_type overflow(int_type) override { return traits_type::eof(); }
};
}  // namespace

TEST(Serializer, RoundTripAndExactFormat) {
    Data x{1, true, 2};
    std::stringstream stream;
    Serializer serializer(stream);
    ASSERT_EQ(serializer.save(x), Error::NoError);
    EXPECT_EQ(stream.str(), "1 true 2 ");
    Data y{0, false, 0};
    Deserializer deserializer(stream);
    ASSERT_EQ(deserializer.load(y), Error::NoError);
    EXPECT_EQ(y.a, x.a);
    EXPECT_EQ(y.b, x.b);
    EXPECT_EQ(y.c, x.c);
}

TEST(Serializer, BoundariesBooleansAndTemporaryValues) {
    std::ostringstream stream;
    Serializer serializer(stream);
    EXPECT_EQ(serializer(std::uint64_t{0}, false, maximum, true),
              Error::NoError);
    EXPECT_EQ(stream.str(), "0 false 18446744073709551615 true ");
}

TEST(Serializer, ConstFieldsAndStreamFlags) {
    std::ostringstream stream;
    stream << std::hex << std::showbase << std::boolalpha << std::setw(20)
           << std::setfill('_');
    const std::uint64_t number = 255;
    const bool flag = false;
    Serializer serializer(stream);
    EXPECT_EQ(serializer(number, flag), Error::NoError);
    EXPECT_EQ(stream.str(), "255 false ");
}

TEST(Serializer, EmptyArgumentListsAndEmptyObjects) {
    std::stringstream stream;
    Serializer serializer(stream);
    Deserializer deserializer(stream);
    Empty empty;
    EXPECT_EQ(serializer(), Error::NoError);
    EXPECT_EQ(serializer.save(empty), Error::NoError);
    EXPECT_EQ(deserializer(), Error::NoError);
    EXPECT_EQ(deserializer.load(empty), Error::NoError);
    EXPECT_TRUE(stream.str().empty());
}

TEST(Serializer, PropagatesObjectErrors) {
    std::stringstream stream;
    Serializer serializer(stream);
    Deserializer deserializer(stream);
    Rejecting object;
    EXPECT_EQ(serializer.save(object), Error::CorruptedArchive);
    EXPECT_EQ(deserializer.load(object), Error::CorruptedArchive);
}

TEST(Serializer, RejectsUnsupportedTypesWithoutConversion) {
    std::stringstream stream;
    Serializer serializer(stream);
    Deserializer deserializer(stream);
    int integer = 1;
    double real = 1;
    std::string text = "true";
    EXPECT_EQ(serializer(integer), Error::CorruptedArchive);
    EXPECT_EQ(serializer(real), Error::CorruptedArchive);
    EXPECT_EQ(serializer(text), Error::CorruptedArchive);
    EXPECT_EQ(deserializer(integer), Error::CorruptedArchive);
    EXPECT_EQ(deserializer(real), Error::CorruptedArchive);
    EXPECT_EQ(deserializer(text), Error::CorruptedArchive);
    EXPECT_TRUE(stream.str().empty());
    EXPECT_EQ(integer, 1);
    EXPECT_EQ(real, 1);
    EXPECT_EQ(text, "true");
}

TEST(Deserializer, AcceptsDecimalBoundariesAndLeadingZeros) {
    for (const auto text :
         {"0", "0000", "1", "000123", "18446744073709551615"}) {
        std::istringstream stream(text);
        Deserializer deserializer(stream);
        std::uint64_t value = 99;
        ASSERT_EQ(deserializer(value), Error::NoError) << text;
        EXPECT_EQ(value, std::stoull(text));
    }
}

TEST(Deserializer, RejectsInvalidIntegersAndPreservesField) {
    for (const auto text : {"", " ", "-1", "+1", "-0", "1.0", "1e2", "0x10",
                            "12a", "a12", "true", "18446744073709551616",
                            "9999999999999999999999999999999999999999999"}) {
        std::istringstream stream(text);
        Deserializer deserializer(stream);
        std::uint64_t value = 42;
        EXPECT_EQ(deserializer(value), Error::CorruptedArchive) << text;
        EXPECT_EQ(value, 42U) << text;
    }
    std::istringstream embedded(
        std::string("12\0"
                    "3",
                    4));
    Deserializer deserializer(embedded);
    std::uint64_t value = 42;
    EXPECT_EQ(deserializer(value), Error::CorruptedArchive);
    EXPECT_EQ(value, 42U);
}

TEST(Deserializer, AcceptsOnlyExactBoolTokens) {
    for (const bool initial : {false, true}) {
        for (const auto text : {"", " ", "0", "1", "True", "FALSE", "truefalse",
                                "true!", "false0", "yes", "+true"}) {
            std::istringstream stream(text);
            Deserializer deserializer(stream);
            bool value = initial;
            EXPECT_EQ(deserializer(value), Error::CorruptedArchive) << text;
            EXPECT_EQ(value, initial);
        }
    }
    std::istringstream stream("true false");
    Deserializer deserializer(stream);
    bool first = false, second = true;
    EXPECT_EQ(deserializer(first, second), Error::NoError);
    EXPECT_TRUE(first);
    EXPECT_FALSE(second);
}

TEST(Deserializer, WhitespaceAndInputFlags) {
    std::istringstream stream(" \n\t255\r\ntrue\t00042  ");
    stream >> std::hex;
    Deserializer deserializer(stream);
    Data data{0, false, 0};
    EXPECT_EQ(deserializer.load(data), Error::NoError);
    EXPECT_EQ(data.a, 255U);
    EXPECT_TRUE(data.b);
    EXPECT_EQ(data.c, 42U);
}

TEST(Deserializer, ReadsEntireValidTokensRegardlessOfInputWidth) {
    std::istringstream stream("18446744073709551615 true 42");
    Deserializer deserializer(stream);
    std::uint64_t value = 0;
    bool flag = false;
    stream >> std::setw(1);
    ASSERT_EQ(deserializer(value), Error::NoError);
    EXPECT_EQ(value, maximum);
    stream >> std::setw(2);
    ASSERT_EQ(deserializer(flag), Error::NoError);
    EXPECT_TRUE(flag);
    stream >> std::setw(1);
    ASSERT_EQ(deserializer(value), Error::NoError);
    EXPECT_EQ(value, 42U);
}

TEST(Deserializer, RejectsEntireInvalidIntegersDespiteInputWidth) {
    for (const auto text : {"12x", "18446744073709551616"}) {
        std::istringstream stream(std::string(text) + " 9");
        stream >> std::setw(2);
        Deserializer deserializer(stream);
        std::uint64_t value = 42;
        EXPECT_EQ(deserializer(value), Error::CorruptedArchive) << text;
        EXPECT_EQ(value, 42U) << text;
        ASSERT_EQ(deserializer(value), Error::NoError) << text;
        EXPECT_EQ(value, 9U) << text;
    }
}

TEST(Deserializer, RejectsEntireInvalidBooleansDespiteInputWidth) {
    for (const auto text : {"truefalse", "false0"}) {
        std::istringstream stream(std::string(text) + " 9");
        stream >> std::setw(text[0] == 't' ? 4 : 5);
        Deserializer deserializer(stream);
        bool value = text[0] != 't';
        const bool initial = value;
        EXPECT_EQ(deserializer(value), Error::CorruptedArchive) << text;
        EXPECT_EQ(value, initial) << text;
        std::uint64_t next = 0;
        ASSERT_EQ(deserializer(next), Error::NoError) << text;
        EXPECT_EQ(next, 9U) << text;
    }
}

TEST(Deserializer, StopsAtFirstErrorAndKeepsRemainingFields) {
    for (const auto text : {"invalid true 9", "1 invalid 9", "1 true invalid",
                            "", "1", "1 true"}) {
        std::istringstream stream(text);
        Deserializer deserializer(stream);
        Data data{7, false, 8};
        EXPECT_EQ(deserializer.load(data), Error::CorruptedArchive) << text;
        EXPECT_EQ(data.c, 8U);
    }
    std::istringstream stream("1 invalid 99");
    Deserializer deserializer(stream);
    Data data{7, false, 8};
    EXPECT_EQ(deserializer.load(data), Error::CorruptedArchive);
    EXPECT_EQ(data.a, 1U);
    EXPECT_FALSE(data.b);
    std::uint64_t next = 0;
    EXPECT_EQ(deserializer(next), Error::NoError);
    EXPECT_EQ(next, 99U);
}

TEST(Serializer, StopsWritingAtUnsupportedField) {
    std::ostringstream stream;
    Serializer serializer(stream);
    EXPECT_EQ(serializer(std::uint64_t{1}, 42, true), Error::CorruptedArchive);
    EXPECT_EQ(stream.str(), "1 ");
}

TEST(Serializer, MultipleObjectsInOneStream) {
    Data x{maximum, false, 0}, y{42, true, 17};
    std::stringstream stream;
    Serializer serializer(stream);
    ASSERT_EQ(serializer.save(x), Error::NoError);
    ASSERT_EQ(serializer.save(y), Error::NoError);
    Deserializer deserializer(stream);
    Data first{}, second{};
    ASSERT_EQ(deserializer.load(first), Error::NoError);
    ASSERT_EQ(deserializer.load(second), Error::NoError);
    EXPECT_EQ(first.a, x.a);
    EXPECT_EQ(first.b, x.b);
    EXPECT_EQ(first.c, x.c);
    EXPECT_EQ(second.a, y.a);
    EXPECT_EQ(second.b, y.b);
    EXPECT_EQ(second.c, y.c);
    EXPECT_EQ(deserializer.load(first), Error::CorruptedArchive);
}

TEST(Serializer, ReportsOutputFailures) {
    for (const auto state : {std::ios::failbit, std::ios::badbit}) {
        std::ostringstream stream;
        stream.setstate(state);
        Serializer serializer(stream);
        EXPECT_EQ(serializer(true), Error::CorruptedArchive);
    }
    FailingBuffer buffer;
    std::ostream stream(&buffer);
    Serializer serializer(stream);
    EXPECT_EQ(serializer(maximum), Error::CorruptedArchive);
}

TEST(Deserializer, ReportsInputFailures) {
    for (const auto state : {std::ios::failbit, std::ios::badbit}) {
        std::istringstream stream("42 true");
        stream.setstate(state);
        Deserializer deserializer(stream);
        std::uint64_t value = 7;
        bool flag = false;
        EXPECT_EQ(deserializer(value, flag), Error::CorruptedArchive);
        EXPECT_EQ(value, 7U);
        EXPECT_FALSE(flag);
    }
}

TEST(Serializer, RandomRoundTripsAcrossUint64Range) {
    std::mt19937_64 generator(42);
    for (int i = 0; i < 5000; ++i) {
        Data original{generator(), (generator() & 1) != 0, generator()};
        std::stringstream stream;
        Serializer serializer(stream);
        ASSERT_EQ(serializer.save(original), Error::NoError);
        Deserializer deserializer(stream);
        Data restored{};
        ASSERT_EQ(deserializer.load(restored), Error::NoError);
        EXPECT_EQ(restored.a, original.a);
        EXPECT_EQ(restored.b, original.b);
        EXPECT_EQ(restored.c, original.c);
    }
}
