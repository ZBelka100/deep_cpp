#include <limits>
#include <ostream>
#include <stdexcept>
#include <utility>

#include "bigint.h"

namespace {
std::size_t checkedSize(std::size_t left, std::size_t right) {
    if (left > std::numeric_limits<std::size_t>::max() - right) {
        throw std::length_error("BigInt is too large");
    }
    return left + right;
}
}  // namespace

BigInt::BigInt(std::size_t size, bool negative)
    : digits_(size ? new std::uint8_t[size]{} : nullptr),
      size_(size),
      negative_(size && negative) {}

BigInt::BigInt(std::int32_t value) {
    // Widen before negation to support INT32_MIN.
    const std::int64_t wide = value;
    std::uint64_t magnitude = wide < 0 ? -wide : wide;
    auto remaining = magnitude;
    while (remaining) {
        ++size_;
        remaining /= 10;
    }
    if (size_) {
        digits_ = new std::uint8_t[size_];
        negative_ = value < 0;
        for (std::size_t i = 0; i < size_; ++i) {
            digits_[i] = magnitude % 10;
            magnitude /= 10;
        }
    }
}

BigInt::BigInt(const std::string& value) {
    std::size_t start = 0;
    if (!value.empty() && (value[0] == '-' || value[0] == '+')) {
        start = 1;
    }
    if (start == value.size()) {
        throw std::invalid_argument("BigInt requires decimal digits");
    }
    for (std::size_t i = start; i < value.size(); ++i) {
        if (value[i] < '0' || value[i] > '9') {
            throw std::invalid_argument("Invalid BigInt decimal digit");
        }
    }
    while (start < value.size() && value[start] == '0') {
        ++start;
    }
    size_ = value.size() - start;
    if (size_) {
        digits_ = new std::uint8_t[size_];
        negative_ = value[0] == '-';
        for (std::size_t i = 0; i < size_; ++i) {
            digits_[i] = value[value.size() - i - 1] - '0';
        }
    }
}

BigInt::~BigInt() { delete[] digits_; }

BigInt::BigInt(const BigInt& other) : BigInt(other.size_, other.negative_) {
    for (std::size_t i = 0; i < size_; ++i) {
        digits_[i] = other.digits_[i];
    }
}

BigInt& BigInt::operator=(const BigInt& other) {
    BigInt copy(other);
    swap(copy);
    return *this;
}

BigInt::BigInt(BigInt&& other) noexcept { swap(other); }

BigInt& BigInt::operator=(BigInt&& other) noexcept {
    if (this != &other) {
        BigInt moved(std::move(other));
        swap(moved);
    }
    return *this;
}

void BigInt::swap(BigInt& other) noexcept {
    std::swap(digits_, other.digits_);
    std::swap(size_, other.size_);
    std::swap(negative_, other.negative_);
}

void BigInt::normalize() noexcept {
    while (size_ && digits_[size_ - 1] == 0) {
        --size_;
    }
    if (!size_) {
        negative_ = false;
    }
}

int BigInt::compareMagnitude(const BigInt& other) const noexcept {
    if (size_ != other.size_) {
        return size_ < other.size_ ? -1 : 1;
    }
    for (std::size_t i = size_; i > 0; --i) {
        if (digits_[i - 1] != other.digits_[i - 1]) {
            return digits_[i - 1] < other.digits_[i - 1] ? -1 : 1;
        }
    }
    return 0;
}

BigInt BigInt::operator-() const {
    BigInt result(*this);
    if (size_) {
        result.negative_ = !negative_;
    }
    return result;
}

BigInt BigInt::operator+(const BigInt& other) const {
    if (negative_ == other.negative_) {
        const auto length = size_ > other.size_ ? size_ : other.size_;
        BigInt result(checkedSize(length, 1), negative_);
        unsigned carry = 0;
        for (std::size_t i = 0; i < length; ++i) {
            const unsigned sum = carry + (i < size_ ? digits_[i] : 0) +
                                 (i < other.size_ ? other.digits_[i] : 0);
            result.digits_[i] = sum % 10;
            carry = sum / 10;
        }
        result.digits_[length] = carry;
        result.normalize();
        return result;
    }
    const bool smaller = compareMagnitude(other) < 0;
    const BigInt& large = smaller ? other : *this;
    const BigInt& small = smaller ? *this : other;
    BigInt result(large.size_, large.negative_);
    int borrow = 0;
    for (std::size_t i = 0; i < large.size_; ++i) {
        int digit = large.digits_[i] - borrow -
                    (i < small.size_ ? small.digits_[i] : 0);
        borrow = digit < 0;
        result.digits_[i] = digit + (borrow ? 10 : 0);
    }
    result.normalize();
    return result;
}

BigInt BigInt::operator-(const BigInt& other) const { return *this + (-other); }

BigInt BigInt::operator*(const BigInt& other) const {
    if (!size_ || !other.size_) {
        return BigInt();
    }
    BigInt result(checkedSize(size_, other.size_),
                  negative_ != other.negative_);
    for (std::size_t i = 0; i < size_; ++i) {
        unsigned carry = 0;
        for (std::size_t j = 0; j < other.size_; ++j) {
            const unsigned product =
                result.digits_[i + j] + digits_[i] * other.digits_[j] + carry;
            result.digits_[i + j] = product % 10;
            carry = product / 10;
        }
        result.digits_[i + other.size_] = carry;
    }
    result.normalize();
    return result;
}

BigInt BigInt::operator+(std::int32_t other) const {
    return *this + BigInt(other);
}
BigInt BigInt::operator-(std::int32_t other) const {
    return *this - BigInt(other);
}
BigInt BigInt::operator*(std::int32_t other) const {
    return *this * BigInt(other);
}

BigInt operator+(std::int32_t left, const BigInt& right) {
    return right + left;
}
BigInt operator-(std::int32_t left, const BigInt& right) {
    return BigInt(left) - right;
}
BigInt operator*(std::int32_t left, const BigInt& right) {
    return right * left;
}

bool BigInt::operator==(const BigInt& other) const noexcept {
    return negative_ == other.negative_ && compareMagnitude(other) == 0;
}
bool BigInt::operator!=(const BigInt& other) const noexcept {
    return !(*this == other);
}
bool BigInt::operator<(const BigInt& other) const noexcept {
    if (negative_ != other.negative_) {
        return negative_;
    }
    const int comparison = compareMagnitude(other);
    return negative_ ? comparison > 0 : comparison < 0;
}
bool BigInt::operator<=(const BigInt& other) const noexcept {
    return !(other < *this);
}
bool BigInt::operator>(const BigInt& other) const noexcept {
    return other < *this;
}
bool BigInt::operator>=(const BigInt& other) const noexcept {
    return !(*this < other);
}

std::ostream& operator<<(std::ostream& stream, const BigInt& value) {
    std::string text;
    if (value.negative_) {
        text += '-';
    }
    for (std::size_t i = value.size_; i > 0; --i) {
        text += static_cast<char>('0' + value.digits_[i - 1]);
    }
    return stream << (value.size_ ? text : "0");
}
