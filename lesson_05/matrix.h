#ifndef MATRIX_H
#define MATRIX_H

#include <cstddef>
#include <cstdint>
#include <iosfwd>

class Matrix {
 public:
  class ProxyRow {
   public:
    std::int32_t& operator[](std::size_t column) const;

   private:
    friend class Matrix;
    ProxyRow(std::int32_t* data, std::size_t columns) noexcept;

    std::int32_t* data_;
    std::size_t columns_;
  };

  class ConstProxyRow {
   public:
    const std::int32_t& operator[](std::size_t column) const;

   private:
    friend class Matrix;
    ConstProxyRow(const std::int32_t* data, std::size_t columns) noexcept;

    const std::int32_t* data_;
    std::size_t columns_;
  };

  Matrix(std::size_t rows, std::size_t columns);
  ~Matrix();

  Matrix(const Matrix& other);
  Matrix& operator=(const Matrix& other);
  Matrix(Matrix&& other) noexcept;
  Matrix& operator=(Matrix&& other) noexcept;

  std::size_t getRows() const noexcept;
  std::size_t getColumns() const noexcept;

  ProxyRow operator[](std::size_t row);
  ConstProxyRow operator[](std::size_t row) const;

  Matrix& operator*=(std::int32_t scalar);
  Matrix operator+(const Matrix& other) const;
  bool operator==(const Matrix& other) const noexcept;
  bool operator!=(const Matrix& other) const noexcept;

  friend std::ostream& operator<<(std::ostream& stream, const Matrix& matrix);

 private:
  void swap(Matrix& other) noexcept;

  std::size_t rows_;
  std::size_t columns_;
  std::int32_t* data_;
};

#endif
