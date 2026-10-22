#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include "matrix.h"

namespace {
constexpr auto minimum = std::numeric_limits<std::int32_t>::min();
constexpr auto maximum = std::numeric_limits<std::int32_t>::max();

static_assert(
    std::is_same_v<decltype(std::declval<Matrix&>()[0][0]), std::int32_t&>);
static_assert(std::is_same_v<decltype(std::declval<const Matrix&>()[0][0]),
                             const std::int32_t&>);
static_assert(!std::is_assignable_v<
              decltype(std::declval<const Matrix&>()[0][0]), std::int32_t>);
static_assert(std::is_nothrow_move_constructible_v<Matrix>);
static_assert(std::is_nothrow_move_assignable_v<Matrix>);

class MatrixTest : public ::testing::Test {
 protected:
  Matrix matrix{2, 3};

  void SetUp() override {
    constexpr std::int32_t values[2][3] = {{1, -2, 3}, {0, 5, -6}};
    for (std::size_t row = 0; row < 2; ++row) {
      for (std::size_t column = 0; column < 3; ++column) {
        matrix[row][column] = values[row][column];
      }
    }
  }
};

TEST(MatrixConstructionTest,
     PreservesDimensionsAndInitializesEveryElementToZero) {
  const Matrix matrix(3, 5);

  EXPECT_EQ(matrix.getRows(), 3U);
  EXPECT_EQ(matrix.getColumns(), 5U);
  for (std::size_t row = 0; row < matrix.getRows(); ++row) {
    for (std::size_t column = 0; column < matrix.getColumns(); ++column) {
      EXPECT_EQ(matrix[row][column], 0);
    }
  }
}

TEST(MatrixConstructionTest, SingleElementCanHoldTheWholeInt32Range) {
  Matrix matrix(1, 1);
  matrix[0][0] = minimum;
  EXPECT_EQ(matrix[0][0], minimum);
  matrix[0][0] = maximum;
  EXPECT_EQ(matrix[0][0], maximum);
}

TEST(MatrixConstructionTest, ZeroDimensionsPreserveTheRequestedShape) {
  const std::size_t shapes[][2] = {{0, 0}, {0, 7}, {4, 0}};
  for (const auto& shape : shapes) {
    const Matrix matrix(shape[0], shape[1]);
    EXPECT_EQ(matrix.getRows(), shape[0]);
    EXPECT_EQ(matrix.getColumns(), shape[1]);
  }
}

TEST(MatrixConstructionTest, RejectsOverflowingElementCountBeforeAllocation) {
  const auto huge = std::numeric_limits<std::size_t>::max();

  EXPECT_THROW((Matrix(huge, 2)), std::length_error);
  EXPECT_THROW((Matrix(2, huge)), std::length_error);
}

TEST(MatrixConstructionTest, RejectsOverflowingByteCountBeforeAllocation) {
  const auto too_many =
      std::numeric_limits<std::size_t>::max() / sizeof(std::int32_t) + 1;

  EXPECT_THROW((Matrix(too_many, 1)), std::length_error);
  EXPECT_THROW((Matrix(1, too_many)), std::length_error);
}

TEST(MatrixConstructionTest,
     ZeroDimensionDoesNotAllocateForAHugeOtherDimension) {
  const auto huge = std::numeric_limits<std::size_t>::max();
  const Matrix no_columns(huge, 0);
  const Matrix no_rows(0, huge);

  EXPECT_EQ(no_columns.getRows(), huge);
  EXPECT_EQ(no_rows.getColumns(), huge);
  EXPECT_THROW(no_columns[huge - 1][0], std::out_of_range);
  EXPECT_THROW(no_rows[0][0], std::out_of_range);
  std::ostringstream stream;
  stream << no_columns << no_rows;
  EXPECT_TRUE(stream.str().empty());
}

TEST(MatrixAccessTest, EachCoordinateStoresAnIndependentValue) {
  Matrix matrix(3, 5);
  for (std::size_t row = 0; row < 3; ++row) {
    for (std::size_t column = 0; column < 5; ++column) {
      matrix[row][column] = static_cast<std::int32_t>(row * 10 + column);
    }
  }

  const Matrix& read_only = matrix;
  for (std::size_t row = 0; row < 3; ++row) {
    for (std::size_t column = 0; column < 5; ++column) {
      EXPECT_EQ(read_only[row][column],
                static_cast<std::int32_t>(row * 10 + column));
    }
  }
}

TEST_F(MatrixTest, ElementAccessReturnsAReferenceAndSupportsNumericConversion) {
  std::int32_t& element = matrix[1][2];
  element = 42;
  const double value = matrix[1][2];

  EXPECT_EQ(matrix[1][2], 42);
  EXPECT_DOUBLE_EQ(value, 42.0);
}

TEST_F(MatrixTest, RowProxyCanBeStoredAndUsed) {
  auto row = matrix[1];
  row[0] = 10;
  row[2] = 20;
  const Matrix& read_only = matrix;
  auto const_row = read_only[1];

  EXPECT_EQ(matrix[1][0], 10);
  EXPECT_EQ(const_row[2], 20);
  EXPECT_THROW(row[3], std::out_of_range);
  EXPECT_THROW(const_row[3], std::out_of_range);
}

TEST_F(MatrixTest, NonConstAccessChecksBothIndices) {
  EXPECT_THROW(matrix[2], std::out_of_range);
  EXPECT_THROW(matrix[0][3], std::out_of_range);
  EXPECT_THROW(matrix[2][0] = 1, std::out_of_range);
  EXPECT_THROW(matrix[1][3] = 1, std::out_of_range);
  EXPECT_THROW(matrix[static_cast<std::size_t>(-1)], std::out_of_range);
  EXPECT_THROW(matrix[0][static_cast<std::size_t>(-1)], std::out_of_range);
}

TEST_F(MatrixTest, ConstAccessChecksBothIndices) {
  const Matrix& read_only = matrix;

  EXPECT_THROW(read_only[2], std::out_of_range);
  EXPECT_THROW(read_only[0][3], std::out_of_range);
  EXPECT_THROW(read_only[static_cast<std::size_t>(-1)], std::out_of_range);
  EXPECT_THROW(read_only[0][static_cast<std::size_t>(-1)], std::out_of_range);
}

TEST_F(MatrixTest, OutOfRangeExceptionsHaveAnEmptyMessage) {
  const auto check = [](auto action) {
    try {
      action();
      FAIL() << "Expected std::out_of_range";
    } catch (const std::out_of_range& error) {
      EXPECT_STREQ(error.what(), "");
    }
  };
  const Matrix& read_only = matrix;

  check([&]() { (void)matrix[2]; });
  check([&]() { (void)matrix[0][3]; });
  check([&]() { (void)read_only[2]; });
  check([&]() { (void)read_only[0][3]; });
}

TEST(MatrixAccessTest, EmptyMatricesRejectEveryElementAccess) {
  Matrix no_rows(0, 3);
  Matrix no_columns(3, 0);
  const Matrix& const_no_rows = no_rows;
  const Matrix& const_no_columns = no_columns;

  EXPECT_THROW(no_rows[0][0], std::out_of_range);
  EXPECT_THROW(no_columns[0][0], std::out_of_range);
  EXPECT_THROW(const_no_rows[0][0], std::out_of_range);
  EXPECT_THROW(const_no_columns[0][0], std::out_of_range);
}

TEST_F(MatrixTest, MultiplicationChangesEveryElementAndPreservesShape) {
  const Matrix original = matrix;
  Matrix& result = (matrix *= 3);

  EXPECT_EQ(&result, &matrix);
  EXPECT_EQ(matrix.getRows(), 2U);
  EXPECT_EQ(matrix.getColumns(), 3U);
  for (std::size_t row = 0; row < 2; ++row) {
    for (std::size_t column = 0; column < 3; ++column) {
      EXPECT_EQ(matrix[row][column], original[row][column] * 3);
    }
  }
}

TEST_F(MatrixTest, MultiplicationByZeroClearsAllElements) {
  matrix *= 0;

  EXPECT_EQ(matrix, Matrix(2, 3));
}

TEST_F(MatrixTest, MultiplicationByOnePreservesAllElements) {
  const Matrix original = matrix;
  matrix *= 1;

  EXPECT_EQ(matrix, original);
}

TEST_F(MatrixTest, NegativeScalarAndChainedMultiplicationWork) {
  const Matrix original = matrix;
  (matrix *= -2) *= 3;

  for (std::size_t row = 0; row < 2; ++row) {
    for (std::size_t column = 0; column < 3; ++column) {
      EXPECT_EQ(matrix[row][column], original[row][column] * -6);
    }
  }
}

TEST(MatrixArithmeticTest, MultiplicationAcceptsInt32Boundaries) {
  Matrix matrix(1, 2);
  matrix[0][0] = minimum;
  matrix[0][1] = maximum;
  matrix *= 1;
  EXPECT_EQ(matrix[0][0], minimum);
  EXPECT_EQ(matrix[0][1], maximum);
  matrix *= 0;
  EXPECT_EQ(matrix, Matrix(1, 2));

  matrix[0][1] = 1;
  matrix *= minimum;
  EXPECT_EQ(matrix[0][0], 0);
  EXPECT_EQ(matrix[0][1], minimum);
}

TEST(MatrixArithmeticTest,
     PositiveMultiplicationOverflowLeavesAllElementsUnchanged) {
  Matrix matrix(1, 2);
  matrix[0][0] = 7;
  matrix[0][1] = maximum;
  const Matrix original = matrix;

  EXPECT_THROW(matrix *= 2, std::overflow_error);
  EXPECT_EQ(matrix, original);
}

TEST(MatrixArithmeticTest, NegativeAndExtremeMultiplicationOverflowIsDetected) {
  Matrix matrix(1, 2);
  matrix[0][0] = 7;
  matrix[0][1] = minimum;
  const Matrix original = matrix;

  EXPECT_THROW(matrix *= 2, std::overflow_error);
  EXPECT_EQ(matrix, original);
  EXPECT_THROW(matrix *= -1, std::overflow_error);
  EXPECT_EQ(matrix, original);
  matrix[0][0] = 0;
  EXPECT_THROW(matrix *= minimum, std::overflow_error);
  EXPECT_EQ(matrix[0][1], minimum);
}

TEST_F(MatrixTest, AdditionCombinesEveryElementWithoutChangingEitherOperand) {
  Matrix other(2, 3);
  for (std::size_t row = 0; row < 2; ++row) {
    for (std::size_t column = 0; column < 3; ++column) {
      other[row][column] = 10;
    }
  }
  const Matrix original_left = matrix;
  const Matrix original_right = other;
  const Matrix result = matrix + other;

  EXPECT_EQ(result.getRows(), 2U);
  EXPECT_EQ(result.getColumns(), 3U);
  for (std::size_t row = 0; row < 2; ++row) {
    for (std::size_t column = 0; column < 3; ++column) {
      EXPECT_EQ(result[row][column], original_left[row][column] + 10);
    }
  }
  EXPECT_EQ(matrix, original_left);
  EXPECT_EQ(other, original_right);
}

TEST_F(MatrixTest, ConstOperandsAndSelfAdditionAreSupported) {
  const Matrix original = matrix;
  const Matrix result = original + original;

  for (std::size_t row = 0; row < 2; ++row) {
    for (std::size_t column = 0; column < 3; ++column) {
      EXPECT_EQ(result[row][column], original[row][column] * 2);
    }
  }
  EXPECT_EQ(original, matrix);
}

TEST_F(MatrixTest, AdditionResultOwnsIndependentStorage) {
  Matrix result = matrix + Matrix(2, 3);
  result[0][0] = 100;
  matrix[1][2] = 200;

  EXPECT_EQ(matrix[0][0], 1);
  EXPECT_EQ(result[1][2], -6);
}

TEST(MatrixArithmeticTest, AdditionCanBeChained) {
  Matrix first(1, 1);
  Matrix second(1, 1);
  Matrix third(1, 1);
  first[0][0] = 2;
  second[0][0] = 3;
  third[0][0] = -1;

  const Matrix result = first + second + third;

  EXPECT_EQ(result[0][0], 4);
}

TEST_F(MatrixTest,
       AdditionRejectsDifferentRowsColumnsAndEqualAreaWithDifferentShape) {
  EXPECT_THROW(matrix + Matrix(1, 3), std::invalid_argument);
  EXPECT_THROW(matrix + Matrix(2, 4), std::invalid_argument);
  EXPECT_THROW(matrix + Matrix(3, 2), std::invalid_argument);
}

TEST(MatrixArithmeticTest,
     EmptyMatricesSupportArithmeticOnlyForMatchingShapes) {
  const std::size_t shapes[][2] = {{0, 0}, {0, 3}, {3, 0}};
  for (const auto& shape : shapes) {
    Matrix matrix(shape[0], shape[1]);
    EXPECT_NO_THROW(matrix *= minimum);
    const Matrix result = matrix + matrix;
    EXPECT_EQ(result.getRows(), shape[0]);
    EXPECT_EQ(result.getColumns(), shape[1]);
  }

  EXPECT_THROW(Matrix(0, 3) + Matrix(0, 4), std::invalid_argument);
  EXPECT_THROW(Matrix(3, 0) + Matrix(2, 0), std::invalid_argument);
}

TEST(MatrixArithmeticTest, AdditionAcceptsBoundaryValuesAndCancellation) {
  Matrix left(1, 3);
  Matrix right(1, 3);
  left[0][0] = maximum;
  left[0][1] = minimum;
  left[0][2] = minimum;
  right[0][2] = maximum;

  const Matrix result = left + right;

  EXPECT_EQ(result[0][0], maximum);
  EXPECT_EQ(result[0][1], minimum);
  EXPECT_EQ(result[0][2], -1);
}

TEST(MatrixArithmeticTest, PositiveAdditionOverflowDoesNotChangeOperands) {
  Matrix left(1, 2);
  Matrix right(1, 2);
  left[0][0] = 7;
  left[0][1] = maximum;
  right[0][0] = 8;
  right[0][1] = 1;
  const Matrix original_left = left;
  const Matrix original_right = right;

  EXPECT_THROW(left + right, std::overflow_error);
  EXPECT_EQ(left, original_left);
  EXPECT_EQ(right, original_right);
}

TEST(MatrixArithmeticTest, NegativeAdditionOverflowDoesNotChangeOperands) {
  Matrix left(1, 1);
  Matrix right(1, 1);
  left[0][0] = minimum;
  right[0][0] = -1;

  EXPECT_THROW(left + right, std::overflow_error);
  EXPECT_EQ(left[0][0], minimum);
  EXPECT_EQ(right[0][0], -1);
  right[0][0] = minimum;
  EXPECT_THROW(left + right, std::overflow_error);
}

TEST_F(MatrixTest, EqualityAndInequalityCompareAllElements) {
  Matrix copy = matrix;
  EXPECT_TRUE(copy == matrix);
  EXPECT_FALSE(copy != matrix);
  EXPECT_TRUE(matrix == matrix);
  EXPECT_FALSE(matrix != matrix);

  copy[1][2] = 100;
  EXPECT_FALSE(copy == matrix);
  EXPECT_TRUE(copy != matrix);
  EXPECT_TRUE(matrix != copy);
}

TEST(MatrixComparisonTest, DifferentShapesAreNotEqualEvenForEmptyMatrices) {
  EXPECT_NE(Matrix(2, 3), Matrix(3, 2));
  EXPECT_NE(Matrix(0, 3), Matrix(0, 4));
  EXPECT_NE(Matrix(0, 3), Matrix(3, 0));
  EXPECT_EQ(Matrix(0, 3), Matrix(0, 3));
  EXPECT_EQ(Matrix(0, 0), Matrix(0, 0));
}

TEST_F(MatrixTest, OutputUsesSpacesAndNewlinesWithoutTrailingWhitespace) {
  const Matrix original = matrix;
  const Matrix& read_only = matrix;
  std::ostringstream stream;

  stream << read_only;

  EXPECT_EQ(stream.str(), "1 -2 3\n0 5 -6");
  EXPECT_EQ(matrix, original);
}

TEST(MatrixOutputTest, SingleRowColumnAndElementAreFormattedCorrectly) {
  Matrix row(1, 3);
  Matrix column(3, 1);
  for (std::size_t i = 0; i < 3; ++i) {
    row[0][i] = static_cast<std::int32_t>(i + 1);
    column[i][0] = static_cast<std::int32_t>(i + 1);
  }
  Matrix single(1, 1);
  single[0][0] = minimum;
  std::ostringstream stream;

  stream << row << '|' << column << '|' << single;

  EXPECT_EQ(stream.str(), "1 2 3|1\n2\n3|-2147483648");
}

TEST(MatrixOutputTest, EmptyMatricesWriteNoCharacters) {
  std::ostringstream stream;

  stream << Matrix(0, 0) << Matrix(0, 3) << Matrix(3, 0);

  EXPECT_TRUE(stream.str().empty());
}

TEST_F(MatrixTest, OutputReturnsTheOriginalStreamAndSupportsChaining) {
  std::ostringstream stream;
  std::ostream& returned = (stream << matrix);
  returned << "\nend";

  EXPECT_EQ(&returned, &stream);
  EXPECT_EQ(stream.str(), "1 -2 3\n0 5 -6\nend");
}

TEST_F(MatrixTest, CopyConstructorMakesAnIndependentDeepCopy) {
  Matrix copy(matrix);
  EXPECT_EQ(copy, matrix);
  copy[0][0] = 100;
  matrix[1][2] = 200;

  EXPECT_EQ(matrix[0][0], 1);
  EXPECT_EQ(copy[1][2], -6);
}

TEST_F(MatrixTest, CopyAssignmentReplacesShapeAndMakesAnIndependentCopy) {
  Matrix target(5, 1);
  target[0][0] = 99;

  Matrix& returned = (target = matrix);

  EXPECT_EQ(&returned, &target);
  EXPECT_EQ(target, matrix);
  target[0][0] = 100;
  matrix[1][2] = 200;
  EXPECT_EQ(matrix[0][0], 1);
  EXPECT_EQ(target[1][2], -6);
}

TEST_F(MatrixTest, CopySelfAssignmentPreservesAllValues) {
  const Matrix original = matrix;
  Matrix& alias = matrix;

  Matrix& returned = (matrix = alias);

  EXPECT_EQ(&returned, &matrix);
  EXPECT_EQ(matrix, original);
}

TEST_F(MatrixTest, CopyAssignmentCanBeChained) {
  Matrix first(1, 1);
  Matrix second(4, 4);
  first = second = matrix;

  EXPECT_EQ(first, matrix);
  EXPECT_EQ(second, matrix);
  first[0][0] = 77;
  second[1][2] = 88;
  EXPECT_EQ(second[0][0], 1);
  EXPECT_EQ(first[1][2], -6);
}

TEST_F(MatrixTest,
       CopyingEmptyMatricesPreservesShapeAndReleasesPreviousStorage) {
  const Matrix empty(4, 0);
  const Matrix copy(empty);
  matrix = empty;

  EXPECT_EQ(copy.getRows(), 4U);
  EXPECT_EQ(copy.getColumns(), 0U);
  EXPECT_EQ(matrix, empty);
  EXPECT_THROW(matrix[0][0], std::out_of_range);

  const Matrix filled(2, 5);
  matrix = filled;
  EXPECT_EQ(matrix, filled);
}

TEST_F(MatrixTest, MoveConstructorTransfersValuesAndLeavesSourceEmpty) {
  const Matrix original = matrix;
  Matrix moved(std::move(matrix));

  EXPECT_EQ(moved, original);
  EXPECT_EQ(matrix.getRows(), 0U);
  EXPECT_EQ(matrix.getColumns(), 0U);
  EXPECT_THROW(matrix[0][0], std::out_of_range);
}

TEST_F(MatrixTest, MoveAssignmentReplacesPreviousStorageAndLeavesSourceEmpty) {
  const Matrix original = matrix;
  Matrix target(10, 10);

  Matrix& returned = (target = std::move(matrix));

  EXPECT_EQ(&returned, &target);
  EXPECT_EQ(target, original);
  EXPECT_EQ(matrix.getRows(), 0U);
  EXPECT_EQ(matrix.getColumns(), 0U);
}

TEST_F(MatrixTest, MoveSelfAssignmentPreservesAllValues) {
  const Matrix original = matrix;
  Matrix& alias = matrix;

  matrix = std::move(alias);

  EXPECT_EQ(matrix, original);
}

TEST_F(MatrixTest, MovedFromMatrixCanBeUsedAndAssignedAgain) {
  Matrix moved(std::move(matrix));
  EXPECT_NO_THROW(matrix *= 5);
  EXPECT_EQ(matrix + Matrix(0, 0), Matrix(0, 0));
  std::ostringstream stream;
  stream << matrix;
  EXPECT_TRUE(stream.str().empty());

  matrix = moved;
  EXPECT_EQ(matrix, moved);
  matrix[0][0] = 99;
  EXPECT_EQ(moved[0][0], 1);
}

TEST(MatrixOwnershipTest, MovingEmptyMatricesPreservesDestinationShape) {
  Matrix source(0, 7);
  Matrix moved(std::move(source));
  EXPECT_EQ(moved.getRows(), 0U);
  EXPECT_EQ(moved.getColumns(), 7U);
  EXPECT_EQ(source, Matrix(0, 0));

  Matrix target(2, 2);
  target = std::move(moved);
  EXPECT_EQ(target.getRows(), 0U);
  EXPECT_EQ(target.getColumns(), 7U);
  EXPECT_EQ(moved, Matrix(0, 0));
}

TEST(MatrixOwnershipTest, RepeatedCopyMoveAndDestructionKeepDataValid) {
  // Санитайзеры проверяют освобождение буферов при выходе из областей
  // видимости.
  for (int iteration = 0; iteration < 100; ++iteration) {
    const auto rows = static_cast<std::size_t>(iteration % 7 + 1);
    Matrix original(rows, 3);
    original[rows - 1][2] = iteration;
    Matrix copy(original);
    Matrix assigned(4, 4);
    assigned = copy;
    Matrix moved(std::move(copy));
    assigned = std::move(moved);

    EXPECT_EQ(assigned, original);
    EXPECT_EQ(copy, Matrix(0, 0));
    EXPECT_EQ(moved, Matrix(0, 0));
  }
}

TEST(MatrixOwnershipTest,
     ExceptionDuringAdditionLeavesOperandsUsableRepeatedly) {
  Matrix left(2, 3);
  Matrix right(2, 3);
  left[1][2] = maximum;
  right[1][2] = 1;

  for (int iteration = 0; iteration < 100; ++iteration) {
    EXPECT_THROW(left + right, std::overflow_error);
    EXPECT_EQ(left[1][2], maximum);
    EXPECT_EQ(right[1][2], 1);
  }
}

TEST(MatrixExampleTest, SupportsTheUsageFromTheAssignment) {
  const std::size_t rows = 5;
  const std::size_t columns = 3;
  Matrix matrix(rows, columns);

  EXPECT_EQ(matrix.getRows(), 5U);
  EXPECT_EQ(matrix.getColumns(), 3U);
  matrix[1][2] = 5;
  const double value = matrix[4][1];
  EXPECT_DOUBLE_EQ(value, 0.0);
  matrix *= 3;

  Matrix first(rows, columns);
  EXPECT_FALSE(first == matrix);
  Matrix second = first + matrix;
  EXPECT_EQ(second[1][2], 15);
  std::ostringstream stream;
  stream << second << std::endl;
  EXPECT_EQ(stream.str(), "0 0 0\n0 0 15\n0 0 0\n0 0 0\n0 0 0\n");
}
}  // namespace
