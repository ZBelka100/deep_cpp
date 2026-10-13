#include <limits>
#include <utility>

#include "parser.h"

namespace {
constexpr bool isDelimiter(char symbol) noexcept {
  return symbol == ' ' || symbol == '\t' || symbol == '\n';
}

constexpr bool isDigit(char symbol) noexcept {
  return symbol >= '0' && symbol <= '9';
}

static_assert(isDelimiter('\n') && !isDelimiter('\r'));
static_assert(isDigit('0') && isDigit('9') && !isDigit('+'));

bool tryParseUint64(const std::string& token, std::uint64_t& value) noexcept {
  if (token.empty()) {
    return false;
  }

  constexpr std::uint64_t max_value = std::numeric_limits<std::uint64_t>::max();
  value = 0;

  for (const char symbol : token) {
    if (!isDigit(symbol)) {
      return false;
    }

    const auto digit = static_cast<std::uint64_t>(symbol - '0');
    // Проверяем границу до умножения и сложения, чтобы избежать переполнения.
    if (value > (max_value - digit) / 10) {
      return false;
    }

    value = value * 10 + digit;
  }

  return true;
}
}  // namespace

void TokenParser::setStartCallback(Callback callback) {
  start_callback_ = std::move(callback);
}

void TokenParser::setEndCallback(Callback callback) {
  end_callback_ = std::move(callback);
}

void TokenParser::setDigitTokenCallback(DigitTokenCallback callback) {
  digit_token_callback_ = std::move(callback);
}

void TokenParser::setStringTokenCallback(StringTokenCallback callback) {
  string_token_callback_ = std::move(callback);
}

void TokenParser::parse(const std::string& text) const {
  if (start_callback_) {
    start_callback_();
  }

  std::string::size_type position = 0;
  while (position < text.size()) {
    while (position < text.size() && isDelimiter(text[position])) {
      ++position;
    }

    if (position == text.size()) {
      break;
    }

    const auto token_begin = position;
    while (position < text.size() && !isDelimiter(text[position])) {
      ++position;
    }

    const std::string token = text.substr(token_begin, position - token_begin);
    std::uint64_t value = 0;
    if (tryParseUint64(token, value)) {
      if (digit_token_callback_) {
        digit_token_callback_(value);
      }
    } else if (string_token_callback_) {
      string_token_callback_(token);
    }
  }

  if (end_callback_) {
    end_callback_();
  }
}
