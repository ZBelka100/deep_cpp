#ifndef BIGINT_H
#define BIGINT_H

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>

class BigInt {
   public:
    BigInt() noexcept = default;
    BigInt(std::int32_t value);
    explicit BigInt(const std::string& value);
    ~BigInt();
    BigInt(const BigInt& other);
    BigInt& operator=(const BigInt& other);
    BigInt(BigInt&& other) noexcept;
    BigInt& operator=(BigInt&& other) noexcept;

    BigInt operator-() const;
    BigInt operator+(const BigInt& other) const;
    BigInt operator-(const BigInt& other) const;
    BigInt operator*(const BigInt& other) const;
    BigInt operator+(std::int32_t other) const;
    BigInt operator-(std::int32_t other) const;
    BigInt operator*(std::int32_t other) const;

    bool operator==(const BigInt& other) const noexcept;
    bool operator!=(const BigInt& other) const noexcept;
    bool operator<(const BigInt& other) const noexcept;
    bool operator<=(const BigInt& other) const noexcept;
    bool operator>(const BigInt& other) const noexcept;
    bool operator>=(const BigInt& other) const noexcept;
    friend std::ostream& operator<<(std::ostream& stream, const BigInt& value);

   private:
    explicit BigInt(std::size_t size, bool negative);
    void swap(BigInt& other) noexcept;
    void normalize() noexcept;
    int compareMagnitude(const BigInt& other) const noexcept;

    std::uint8_t* digits_ = nullptr;
    std::size_t size_ = 0;
    bool negative_ = false;
};

BigInt operator+(std::int32_t left, const BigInt& right);
BigInt operator-(std::int32_t left, const BigInt& right);
BigInt operator*(std::int32_t left, const BigInt& right);

#endif
