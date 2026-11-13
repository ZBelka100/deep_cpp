#ifndef FORMAT_H
#define FORMAT_H

#include <array>
#include <cstddef>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

class FormatError : public std::runtime_error {
   public:
    using std::runtime_error::runtime_error;
};

class InvalidFormatError : public FormatError {
   public:
    using FormatError::FormatError;
};

class ArgumentIndexError : public FormatError {
   public:
    using FormatError::FormatError;
};

namespace format_detail {
template <class T>
std::string toString(T&& value) {
    std::ostringstream stream;
    stream << std::forward<T>(value);
    if (!stream) {
        throw FormatError("Failed to write a format argument");
    }
    return stream.str();
}
}

template <class... ArgsT>
std::string format(std::string_view pattern, ArgsT&&... args) {
    const std::array<std::string, sizeof...(ArgsT)> values{
        format_detail::toString(std::forward<ArgsT>(args))...};
    std::string result;
    result.reserve(pattern.size());

    for (std::size_t position = 0; position < pattern.size();) {
        const char current = pattern[position];
        if (current == '}') {
            throw InvalidFormatError("Unexpected closing brace");
        }
        if (current != '{') {
            result += current;
            ++position;
            continue;
        }

        ++position;
        if (position == pattern.size() || pattern[position] == '}') {
            throw InvalidFormatError("Expected an argument index after '{'");
        }

        std::size_t index = 0;
        bool overflow = false;
        constexpr auto maximum = std::numeric_limits<std::size_t>::max();
        while (position < pattern.size() && pattern[position] != '}') {
            const char digit = pattern[position];
            if (digit < '0' || digit > '9') {
                throw InvalidFormatError(
                    "Argument index must contain digits only");
            }
            const auto number = static_cast<std::size_t>(digit - '0');
            if (index > (maximum - number) / 10) {
                overflow = true;
            }
            if (!overflow) {
                index = index * 10 + number;
            }
            ++position;
        }

        if (position == pattern.size()) {
            throw InvalidFormatError("Missing closing brace");
        }
        if (overflow || index >= values.size()) {
            throw ArgumentIndexError("Argument index is out of range");
        }
        result += values[index];
        ++position;
    }
    return result;
}

#endif
