#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "parser.h"

namespace {
class TokenParserTest : public ::testing::Test {
 protected:
  TokenParser parser;
  std::vector<std::uint64_t> numbers;
  std::vector<std::string> strings;
  std::vector<std::string> events;

  void SetUp() override {
    parser.setStartCallback([this]() { events.emplace_back("start"); });
    parser.setEndCallback([this]() { events.emplace_back("end"); });
    parser.setDigitTokenCallback([this](std::uint64_t value) {
      numbers.push_back(value);
      events.push_back("number:" + std::to_string(value));
    });
    parser.setStringTokenCallback([this](const std::string& token) {
      strings.push_back(token);
      events.push_back("string:" + token);
    });
  }
};

TEST_F(TokenParserTest, EmptyInputCallsOnlyStartAndEnd) {
  parser.parse("");

  EXPECT_TRUE(numbers.empty());
  EXPECT_TRUE(strings.empty());
  EXPECT_EQ(events, (std::vector<std::string>{"start", "end"}));
}

TEST_F(TokenParserTest, DelimitersOnlyProduceNoTokens) {
  parser.parse(" \t\n  \n\t");

  EXPECT_TRUE(numbers.empty());
  EXPECT_TRUE(strings.empty());
  EXPECT_EQ(events, (std::vector<std::string>{"start", "end"}));
}

TEST_F(TokenParserTest, SplitsOnSpaces) {
  parser.parse("hello 42 world");

  EXPECT_EQ(numbers, (std::vector<std::uint64_t>{42}));
  EXPECT_EQ(strings, (std::vector<std::string>{"hello", "world"}));
}

TEST_F(TokenParserTest, SplitsOnTabs) {
  parser.parse("hello\t42\tworld");

  EXPECT_EQ(numbers, (std::vector<std::uint64_t>{42}));
  EXPECT_EQ(strings, (std::vector<std::string>{"hello", "world"}));
}

TEST_F(TokenParserTest, SplitsOnNewlines) {
  parser.parse("hello\n42\nworld");

  EXPECT_EQ(numbers, (std::vector<std::uint64_t>{42}));
  EXPECT_EQ(strings, (std::vector<std::string>{"hello", "world"}));
}

TEST_F(TokenParserTest, MixedRepeatedDelimitersProduceNoEmptyTokens) {
  parser.parse(" \t\nhello  \t42\n\nworld \t\n");

  EXPECT_EQ(events,
            (std::vector<std::string>{"start", "string:hello", "number:42",
                                      "string:world", "end"}));
}

TEST_F(TokenParserTest, HandlesLastTokenWithoutTrailingDelimiter) {
  parser.parse("91");

  EXPECT_EQ(events, (std::vector<std::string>{"start", "number:91", "end"}));
}

TEST_F(TokenParserTest, DoesNotSplitOnOtherWhitespaceCharacters) {
  parser.parse("12\r34 56\v78 90\f12");

  EXPECT_TRUE(numbers.empty());
  EXPECT_EQ(strings, (std::vector<std::string>{"12\r34", "56\v78", "90\f12"}));
}

TEST_F(TokenParserTest, RecognizesUnsignedDecimalNumbers) {
  parser.parse("0 1 9 10 91 1234567890");

  EXPECT_EQ(numbers, (std::vector<std::uint64_t>{0, 1, 9, 10, 91, 1234567890}));
  EXPECT_TRUE(strings.empty());
}

TEST_F(TokenParserTest, LeadingZerosDoNotChangeTheNumericValue) {
  parser.parse("00 001 00042");

  EXPECT_EQ(numbers, (std::vector<std::uint64_t>{0, 1, 42}));
  EXPECT_TRUE(strings.empty());
}

TEST_F(TokenParserTest, AcceptsUint64MaximumAndAdjacentValues) {
  constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
  parser.parse("18446744073709551614 18446744073709551615");

  EXPECT_EQ(numbers, (std::vector<std::uint64_t>{maximum - 1, maximum}));
  EXPECT_TRUE(strings.empty());
}

TEST_F(TokenParserTest, ValuesAboveUint64MaximumAreStrings) {
  parser.parse(
      "18446744073709551616 18446744073709551619 18446744073709551620");

  EXPECT_TRUE(numbers.empty());
  EXPECT_EQ(strings, (std::vector<std::string>{"18446744073709551616",
                                               "18446744073709551619",
                                               "18446744073709551620"}));
}

TEST_F(TokenParserTest, HandlesVeryLongOverflowingTokenAndContinuesParsing) {
  const std::string large_number(10000, '9');
  parser.parse(large_number + " 7 done");

  EXPECT_EQ(numbers, (std::vector<std::uint64_t>{7}));
  EXPECT_EQ(strings, (std::vector<std::string>{large_number, "done"}));
}

TEST_F(TokenParserTest, ArbitrarilyManyLeadingZerosAreAllowed) {
  const std::string zeros(10000, '0');
  parser.parse(zeros + " " + zeros + "42 " + zeros + "18446744073709551615");

  EXPECT_EQ(numbers, (std::vector<std::uint64_t>{
                         0, 42, std::numeric_limits<std::uint64_t>::max()}));
  EXPECT_TRUE(strings.empty());
}

TEST_F(TokenParserTest, OverflowPreservesOriginalTokenIncludingLeadingZeros) {
  const std::string token = "00018446744073709551616";
  parser.parse(token);

  EXPECT_TRUE(numbers.empty());
  EXPECT_EQ(strings, (std::vector<std::string>{token}));
}

TEST_F(TokenParserTest, MixedTokensAreNotSplitIntoNumbersAndLetters) {
  parser.parse("12go go12 12go34 001a");

  EXPECT_TRUE(numbers.empty());
  EXPECT_EQ(strings,
            (std::vector<std::string>{"12go", "go12", "12go34", "001a"}));
}

TEST_F(TokenParserTest, SignsFractionsAndOtherNumericNotationsAreStrings) {
  parser.parse("-15 +15 -0 +0 1.5 1,5 1e3 0xFF 0b10 1_000");

  EXPECT_TRUE(numbers.empty());
  EXPECT_EQ(strings,
            (std::vector<std::string>{"-15", "+15", "-0", "+0", "1.5", "1,5",
                                      "1e3", "0xFF", "0b10", "1_000"}));
}

TEST_F(TokenParserTest, PreservesCasePunctuationAndQuotes) {
  parser.parse("Hello hello ! \"123\" '001'");

  EXPECT_TRUE(numbers.empty());
  EXPECT_EQ(strings, (std::vector<std::string>{"Hello", "hello", "!", "\"123\"",
                                               "'001'"}));
}

TEST_F(TokenParserTest, NonAsciiTextAndDigitsAreStrings) {
  parser.parse("Привет мир ١٢ １２ 123");

  EXPECT_EQ(numbers, (std::vector<std::uint64_t>{123}));
  EXPECT_EQ(strings, (std::vector<std::string>{"Привет", "мир", "١٢", "１２"}));
}

TEST_F(TokenParserTest, EmbeddedNullIsPartOfAStringToken) {
  const std::string token("12\0go", 5);
  parser.parse(token + " 7");

  EXPECT_EQ(numbers, (std::vector<std::uint64_t>{7}));
  EXPECT_EQ(strings, (std::vector<std::string>{token}));
}

TEST_F(TokenParserTest, CallbacksFollowInputOrder) {
  parser.parse("hello 001 18446744073709551616 9 world");

  EXPECT_EQ(events,
            (std::vector<std::string>{"start", "string:hello", "number:1",
                                      "string:18446744073709551616", "number:9",
                                      "string:world", "end"}));
}

TEST_F(TokenParserTest, RepeatedParsingPreservesCallbacksButNotParsingState) {
  parser.parse("word 18446744073709551616");
  parser.parse("");
  parser.parse("002");

  EXPECT_EQ(numbers, (std::vector<std::uint64_t>{2}));
  EXPECT_EQ(events, (std::vector<std::string>{
                        "start", "string:word", "string:18446744073709551616",
                        "end", "start", "end", "start", "number:2", "end"}));
}

TEST_F(TokenParserTest, InputIsNotModified) {
  const std::string input = " \thello 001\n18446744073709551616 ";
  const std::string original = input;
  parser.parse(input);

  EXPECT_EQ(input, original);
}

TEST(TokenParserCallbacksTest, AllCallbacksAreOptional) {
  TokenParser parser;

  EXPECT_NO_THROW(parser.parse(""));
  EXPECT_NO_THROW(parser.parse("hello 42 18446744073709551616"));
}

TEST(TokenParserCallbacksTest, OnlyNumberCallbackCanBeInstalled) {
  TokenParser parser;
  std::vector<std::uint64_t> received;
  parser.setDigitTokenCallback(
      [&received](std::uint64_t value) { received.push_back(value); });

  parser.parse("hello 42 18446744073709551616 001");

  EXPECT_EQ(received, (std::vector<std::uint64_t>{42, 1}));
}

TEST(TokenParserCallbacksTest, OnlyStringCallbackCanBeInstalled) {
  TokenParser parser;
  std::vector<std::string> received;
  parser.setStringTokenCallback(
      [&received](const std::string& token) { received.push_back(token); });

  parser.parse("hello 42 18446744073709551616");

  // Отсутствие числового callback не превращает числа в строки.
  EXPECT_EQ(received,
            (std::vector<std::string>{"hello", "18446744073709551616"}));
}

TEST(TokenParserCallbacksTest, OnlyLifecycleCallbacksCanBeInstalled) {
  TokenParser parser;
  std::vector<std::string> received;
  parser.setStartCallback([&received]() { received.emplace_back("start"); });
  parser.setEndCallback([&received]() { received.emplace_back("end"); });

  parser.parse("hello 42");

  EXPECT_EQ(received, (std::vector<std::string>{"start", "end"}));
}

TEST_F(TokenParserTest, RegisteringNewCallbacksReplacesAllPreviousCallbacks) {
  std::vector<std::string> replacement_events;
  parser.setStartCallback(
      [&replacement_events]() { replacement_events.emplace_back("begin"); });
  parser.setEndCallback(
      [&replacement_events]() { replacement_events.emplace_back("finish"); });
  parser.setDigitTokenCallback([&replacement_events](std::uint64_t value) {
    replacement_events.push_back(std::to_string(value));
  });
  parser.setStringTokenCallback(
      [&replacement_events](const std::string& token) {
        replacement_events.push_back(token);
      });

  parser.parse("word 7");

  EXPECT_TRUE(events.empty());
  EXPECT_EQ(replacement_events,
            (std::vector<std::string>{"begin", "word", "7", "finish"}));
}

TEST_F(TokenParserTest, DefaultArgumentsDisableCallbacks) {
  parser.setStartCallback();
  parser.setEndCallback();
  parser.setDigitTokenCallback();
  parser.setStringTokenCallback();

  EXPECT_NO_THROW(parser.parse("word 7"));
  EXPECT_TRUE(events.empty());
}

TEST_F(TokenParserTest, NullptrDisablesCallbacks) {
  parser.setStartCallback(nullptr);
  parser.setEndCallback(nullptr);
  parser.setDigitTokenCallback(nullptr);
  parser.setStringTokenCallback(nullptr);

  EXPECT_NO_THROW(parser.parse("word 7"));
  EXPECT_TRUE(events.empty());
}

std::uint64_t function_pointer_value = 0;
int function_pointer_calls = 0;

void recordNumber(std::uint64_t value) {
  function_pointer_value = value;
  ++function_pointer_calls;
}

TEST(TokenParserCallbacksTest, AcceptsAnOrdinaryFunctionPointer) {
  TokenParser parser;
  function_pointer_value = 0;
  function_pointer_calls = 0;
  parser.setDigitTokenCallback(&recordNumber);

  parser.parse("42");

  EXPECT_EQ(function_pointer_value, 42U);
  EXPECT_EQ(function_pointer_calls, 1);
}

TEST(TokenParserCallbacksTest,
     MutableLambdaKeepsItsStateBetweenTokensAndParses) {
  TokenParser parser;
  std::vector<int> sequence;
  parser.setDigitTokenCallback([count = 0, &sequence](std::uint64_t) mutable {
    sequence.push_back(++count);
  });

  parser.parse("10 20");
  parser.parse("30");

  EXPECT_EQ(sequence, (std::vector<int>{1, 2, 3}));
}

TEST_F(TokenParserTest, ExceptionInStartCallbackPreventsTokenAndEndCallbacks) {
  parser.setStartCallback([]() { throw std::runtime_error("start failed"); });

  EXPECT_THROW(parser.parse("word 7"), std::runtime_error);
  EXPECT_TRUE(events.empty());
}

TEST_F(TokenParserTest, ExceptionInNumberCallbackStopsParsingAndSkipsEnd) {
  parser.setDigitTokenCallback(
      [](std::uint64_t) { throw std::runtime_error("number failed"); });

  EXPECT_THROW(parser.parse("before 7 after"), std::runtime_error);
  EXPECT_EQ(events, (std::vector<std::string>{"start", "string:before"}));
}

TEST_F(TokenParserTest, ExceptionInStringCallbackStopsParsingAndSkipsEnd) {
  parser.setStringTokenCallback(
      [](const std::string&) { throw std::runtime_error("string failed"); });

  EXPECT_THROW(parser.parse("1 word 2"), std::runtime_error);
  EXPECT_EQ(events, (std::vector<std::string>{"start", "number:1"}));
}

TEST_F(TokenParserTest, ExceptionInEndCallbackIsPropagated) {
  parser.setEndCallback([]() { throw std::runtime_error("end failed"); });

  EXPECT_THROW(parser.parse("word 7"), std::runtime_error);
  EXPECT_EQ(events,
            (std::vector<std::string>{"start", "string:word", "number:7"}));
}

TEST_F(TokenParserTest, ParserCanBeReusedAfterCallbackException) {
  parser.setStringTokenCallback(
      [](const std::string&) { throw std::runtime_error("failed"); });
  EXPECT_THROW(parser.parse("word 7"), std::runtime_error);

  parser.setStringTokenCallback();
  parser.parse("word 9");

  EXPECT_EQ(numbers, (std::vector<std::uint64_t>{9}));
  EXPECT_EQ(events,
            (std::vector<std::string>{"start", "start", "number:9", "end"}));
}
}  // namespace
