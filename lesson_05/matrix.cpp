#include <limits>
#include <ostream>
#include <stdexcept>
#include <utility>

#include "matrix.h"

namespace {
std::int32_t checkedInt32(std::int64_t value) {
  constexpr auto minimum = std::numeric_limits<std::int32_t>::min();
  constexpr auto maximum = std::numeric_limits<std::int32_t>::max();

  if (value < minimum || value > maximum) {
    throw std::overflow_error("Matrix arithmetic exceeds int32_t range");
  }

  return static_cast<std::int32_t>(value);
}
}  // namespace

Matrix::ProxyRow::ProxyRow(std::int32_t* data, std::size_t columns) noexcept
    : data_(data), columns_(columns) {}

std::int32_t& Matrix::ProxyRow::operator[](std::size_t column) const {
  if (column >= columns_) {
    throw std::out_of_range("");
  }

  return data_[column];
}

Matrix::ConstProxyRow::ConstProxyRow(const std::int32_t* data,
                                     std::size_t columns) noexcept
    : data_(data), columns_(columns) {}

const std::int32_t& Matrix::ConstProxyRow::operator[](
    std::size_t column) const {
  if (column >= columns_) {
    throw std::out_of_range("");
  }

  return data_[column];
}

Matrix::Matrix(std::size_t rows, std::size_t columns)
    : rows_(rows), columns_(columns), data_(nullptr) {
  constexpr auto max_elements =
      std::numeric_limits<std::size_t>::max() / sizeof(std::int32_t);

  // Проверяем размер до умножения и до выделения памяти.
  if (columns_ != 0 && rows_ > max_elements / columns_) {
    throw std::length_error("Matrix allocation size is too large");
  }

  const auto count = rows_ * columns_;
  if (count != 0) {
    data_ = new std::int32_t[count]{};
  }
}

Matrix::~Matrix() { delete[] data_; }

Matrix::Matrix(const Matrix& other) : Matrix(other.rows_, other.columns_) {
  const auto count = rows_ * columns_;
  for (std::size_t i = 0; i < count; ++i) {
    data_[i] = other.data_[i];
  }
}

Matrix& Matrix::operator=(const Matrix& other) {
  if (this != &other) {
    Matrix copy(other);
    swap(copy);
  }

  return *this;
}

Matrix::Matrix(Matrix&& other) noexcept
    : rows_(std::exchange(other.rows_, 0)),
      columns_(std::exchange(other.columns_, 0)),
      data_(std::exchange(other.data_, nullptr)) {}

Matrix& Matrix::operator=(Matrix&& other) noexcept {
  if (this != &other) {
    delete[] data_;
    rows_ = std::exchange(other.rows_, 0);
    columns_ = std::exchange(other.columns_, 0);
    data_ = std::exchange(other.data_, nullptr);
  }

  return *this;
}

void Matrix::swap(Matrix& other) noexcept {
  std::swap(rows_, other.rows_);
  std::swap(columns_, other.columns_);
  std::swap(data_, other.data_);
}

std::size_t Matrix::getRows() const noexcept { return rows_; }

std::size_t Matrix::getColumns() const noexcept { return columns_; }

Matrix::ProxyRow Matrix::operator[](std::size_t row) {
  if (row >= rows_) {
    throw std::out_of_range("");
  }

  // У матрицы с нулём столбцов нет буфера: не выполняем арифметику nullptr.
  return ProxyRow(columns_ == 0 ? nullptr : data_ + row * columns_, columns_);
}

Matrix::ConstProxyRow Matrix::operator[](std::size_t row) const {
  if (row >= rows_) {
    throw std::out_of_range("");
  }

  return ConstProxyRow(columns_ == 0 ? nullptr : data_ + row * columns_,
                       columns_);
}

Matrix& Matrix::operator*=(std::int32_t scalar) {
  const auto count = rows_ * columns_;

  // Сначала проверяем все произведения: при ошибке матрица не изменяется.
  for (std::size_t i = 0; i < count; ++i) {
    checkedInt32(static_cast<std::int64_t>(data_[i]) * scalar);
  }

  for (std::size_t i = 0; i < count; ++i) {
    data_[i] =
        static_cast<std::int32_t>(static_cast<std::int64_t>(data_[i]) * scalar);
  }

  return *this;
}

Matrix Matrix::operator+(const Matrix& other) const {
  if (rows_ != other.rows_ || columns_ != other.columns_) {
    throw std::invalid_argument("Matrix dimensions must match");
  }

  Matrix result(rows_, columns_);
  const auto count = rows_ * columns_;
  for (std::size_t i = 0; i < count; ++i) {
    result.data_[i] =
        checkedInt32(static_cast<std::int64_t>(data_[i]) + other.data_[i]);
  }

  return result;
}

bool Matrix::operator==(const Matrix& other) const noexcept {
  if (rows_ != other.rows_ || columns_ != other.columns_) {
    return false;
  }

  const auto count = rows_ * columns_;
  for (std::size_t i = 0; i < count; ++i) {
    if (data_[i] != other.data_[i]) {
      return false;
    }
  }

  return true;
}

bool Matrix::operator!=(const Matrix& other) const noexcept {
  return !(*this == other);
}

std::ostream& operator<<(std::ostream& stream, const Matrix& matrix) {
  if (matrix.rows_ == 0 || matrix.columns_ == 0) {
    return stream;
  }

  for (std::size_t row = 0; row < matrix.rows_; ++row) {
    if (row != 0) {
      stream << '\n';
    }

    for (std::size_t column = 0; column < matrix.columns_; ++column) {
      if (column != 0) {
        stream << ' ';
      }

      stream << matrix.data_[row * matrix.columns_ + column];
    }
  }

  return stream;
}
