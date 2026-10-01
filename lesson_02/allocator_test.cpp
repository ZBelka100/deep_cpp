#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <type_traits>

#include "allocator.h"

static_assert(!std::is_copy_constructible<Allocator>::value,
              "Copying an owning raw pointer would cause a double delete");
static_assert(!std::is_copy_assignable<Allocator>::value,
              "Copy assignment must not share ownership of the buffer");

class AllocatorTest : public ::testing::Test {
 protected:
  Allocator allocator;
};

TEST_F(AllocatorTest, UninitializedAllocatorReturnsNull) {
  EXPECT_EQ(allocator.alloc(0), nullptr);
  EXPECT_EQ(allocator.alloc(1), nullptr);
  EXPECT_EQ(allocator.alloc(std::numeric_limits<std::size_t>::max()), nullptr);
}

TEST_F(AllocatorTest, ResetBeforeInitializationIsSafe) {
  allocator.reset();
  allocator.reset();
  EXPECT_EQ(allocator.alloc(1), nullptr);

  allocator.makeAllocator(8);
  EXPECT_NE(allocator.alloc(8), nullptr);
}

TEST_F(AllocatorTest, ZeroCapacityReturnsNull) {
  allocator.makeAllocator(0);
  EXPECT_EQ(allocator.alloc(0), nullptr);
  EXPECT_EQ(allocator.alloc(1), nullptr);

  allocator.reset();
  EXPECT_EQ(allocator.alloc(1), nullptr);
}

TEST_F(AllocatorTest, SingleByteBufferIsWritable) {
  allocator.makeAllocator(1);
  char* block = allocator.alloc(1);
  ASSERT_NE(block, nullptr);

  block[0] = 'x';
  EXPECT_EQ(block[0], 'x');
  EXPECT_EQ(allocator.alloc(1), nullptr);
}

TEST_F(AllocatorTest, AllocatesExactlyTheWholeBuffer) {
  allocator.makeAllocator(32);
  char* block = allocator.alloc(32);
  ASSERT_NE(block, nullptr);

  std::fill_n(block, 32, 'a');
  EXPECT_EQ(block[0], 'a');
  EXPECT_EQ(block[31], 'a');
  EXPECT_EQ(allocator.alloc(1), nullptr);
}

TEST_F(AllocatorTest, BlocksAreContiguousAndDoNotOverlap) {
  allocator.makeAllocator(12);
  char* first = allocator.alloc(3);
  char* second = allocator.alloc(4);
  char* third = allocator.alloc(5);

  ASSERT_NE(first, nullptr);
  ASSERT_NE(second, nullptr);
  ASSERT_NE(third, nullptr);
  EXPECT_EQ(second, first + 3);
  EXPECT_EQ(third, first + 7);

  std::fill_n(first, 3, 'a');
  std::fill_n(second, 4, 'b');
  std::fill_n(third, 5, 'c');

  for (std::size_t i = 0; i < 12; ++i) {
    EXPECT_EQ(first[i], i < 3 ? 'a' : (i < 7 ? 'b' : 'c'));
  }
  EXPECT_EQ(allocator.alloc(1), nullptr);
}

TEST_F(AllocatorTest, OversizedRequestDoesNotConsumeMemory) {
  allocator.makeAllocator(10);
  EXPECT_EQ(allocator.alloc(11), nullptr);
  EXPECT_NE(allocator.alloc(10), nullptr);
}

TEST_F(AllocatorTest, FailedRequestKeepsTheCurrentOffset) {
  allocator.makeAllocator(10);
  char* first = allocator.alloc(4);
  ASSERT_NE(first, nullptr);

  EXPECT_EQ(allocator.alloc(7), nullptr);
  EXPECT_EQ(allocator.alloc(6), first + 4);
  EXPECT_EQ(allocator.alloc(1), nullptr);
}

TEST_F(AllocatorTest, ZeroSizeRequestDoesNotConsumeMemory) {
  allocator.makeAllocator(10);
  EXPECT_EQ(allocator.alloc(0), nullptr);

  char* first = allocator.alloc(4);
  ASSERT_NE(first, nullptr);
  EXPECT_EQ(allocator.alloc(0), nullptr);
  EXPECT_EQ(allocator.alloc(6), first + 4);
  EXPECT_EQ(allocator.alloc(0), nullptr);
}

TEST_F(AllocatorTest, HugeRequestDoesNotOverflowTheBoundsCheck) {
  allocator.makeAllocator(16);
  char* first = allocator.alloc(4);
  ASSERT_NE(first, nullptr);

  const auto maximum = std::numeric_limits<std::size_t>::max();
  EXPECT_EQ(allocator.alloc(maximum), nullptr);
  EXPECT_EQ(allocator.alloc(maximum - 3), nullptr);
  EXPECT_EQ(allocator.alloc(12), first + 4);
}

TEST_F(AllocatorTest, ExhaustedBufferRejectsFurtherRequests) {
  allocator.makeAllocator(8);
  ASSERT_NE(allocator.alloc(8), nullptr);

  EXPECT_EQ(allocator.alloc(1), nullptr);
  EXPECT_EQ(allocator.alloc(8), nullptr);
  EXPECT_EQ(allocator.alloc(std::numeric_limits<std::size_t>::max()), nullptr);
}

TEST_F(AllocatorTest, ResetAfterPartialUseReusesTheBeginning) {
  allocator.makeAllocator(16);
  char* first = allocator.alloc(5);
  ASSERT_NE(first, nullptr);

  allocator.reset();
  char* reused = allocator.alloc(16);
  ASSERT_EQ(reused, first);
  std::fill_n(reused, 16, 'r');
  EXPECT_EQ(reused[15], 'r');
  EXPECT_EQ(allocator.alloc(1), nullptr);
}

TEST_F(AllocatorTest, ResetAfterExhaustionRestoresAllCapacity) {
  allocator.makeAllocator(16);
  char* first = allocator.alloc(16);
  ASSERT_NE(first, nullptr);
  ASSERT_EQ(allocator.alloc(1), nullptr);

  allocator.reset();
  EXPECT_EQ(allocator.alloc(6), first);
  EXPECT_EQ(allocator.alloc(10), first + 6);
  EXPECT_EQ(allocator.alloc(1), nullptr);
}

TEST_F(AllocatorTest, RepeatedResetKeepsTheSameBuffer) {
  allocator.makeAllocator(16);
  char* first = allocator.alloc(16);
  ASSERT_NE(first, nullptr);

  for (int i = 0; i < 10; ++i) {
    allocator.reset();
    allocator.reset();
    EXPECT_EQ(allocator.alloc(16), first);
    EXPECT_EQ(allocator.alloc(1), nullptr);
  }
}

TEST_F(AllocatorTest, ReinitializationCanIncreaseCapacity) {
  allocator.makeAllocator(4);
  ASSERT_NE(allocator.alloc(4), nullptr);

  allocator.makeAllocator(32);
  char* block = allocator.alloc(32);
  ASSERT_NE(block, nullptr);
  std::fill_n(block, 32, 'l');
  EXPECT_EQ(block[31], 'l');
  EXPECT_EQ(allocator.alloc(1), nullptr);
}

TEST_F(AllocatorTest, ReinitializationCanDecreaseCapacity) {
  allocator.makeAllocator(32);
  ASSERT_NE(allocator.alloc(20), nullptr);

  allocator.makeAllocator(4);
  EXPECT_EQ(allocator.alloc(5), nullptr);
  char* block = allocator.alloc(4);
  ASSERT_NE(block, nullptr);
  std::fill_n(block, 4, 's');
  EXPECT_EQ(block[3], 's');
  EXPECT_EQ(allocator.alloc(1), nullptr);
}

TEST_F(AllocatorTest, ReinitializationWithSameCapacityResetsOffset) {
  allocator.makeAllocator(16);
  ASSERT_NE(allocator.alloc(13), nullptr);

  allocator.makeAllocator(16);
  EXPECT_NE(allocator.alloc(16), nullptr);
  EXPECT_EQ(allocator.alloc(1), nullptr);
}

TEST_F(AllocatorTest, ReinitializationWithZeroMakesAllocatorEmpty) {
  allocator.makeAllocator(16);
  ASSERT_NE(allocator.alloc(8), nullptr);

  allocator.makeAllocator(0);
  EXPECT_EQ(allocator.alloc(0), nullptr);
  EXPECT_EQ(allocator.alloc(1), nullptr);
  allocator.reset();
  EXPECT_EQ(allocator.alloc(1), nullptr);

  allocator.makeAllocator(8);
  EXPECT_NE(allocator.alloc(8), nullptr);
  EXPECT_EQ(allocator.alloc(1), nullptr);
}

TEST_F(AllocatorTest, ManySmallRequestsUseEveryByte) {
  allocator.makeAllocator(64);
  char* first = allocator.alloc(1);
  ASSERT_NE(first, nullptr);
  first[0] = 0;

  for (std::size_t i = 1; i < 64; ++i) {
    char* block = allocator.alloc(1);
    ASSERT_EQ(block, first + i);
    block[0] = static_cast<char>(i);
  }

  for (std::size_t i = 0; i < 64; ++i) {
    EXPECT_EQ(first[i], static_cast<char>(i));
  }
  EXPECT_EQ(allocator.alloc(1), nullptr);
}

TEST_F(AllocatorTest, AllocatorsHaveIndependentBuffers) {
  Allocator other;
  allocator.makeAllocator(8);
  other.makeAllocator(8);

  char* first = allocator.alloc(8);
  char* second = other.alloc(8);
  ASSERT_NE(first, nullptr);
  ASSERT_NE(second, nullptr);
  std::fill_n(first, 8, 'a');
  std::fill_n(second, 8, 'b');

  allocator.reset();
  allocator.makeAllocator(4);
  for (std::size_t i = 0; i < 8; ++i) {
    EXPECT_EQ(second[i], 'b');
  }
  EXPECT_EQ(other.alloc(1), nullptr);
}

TEST_F(AllocatorTest, RepeatedReinitializationPreservesCorrectCapacity) {
  const std::size_t sizes[] = {1, 32, 4, 128, 0, 9};
  for (int round = 0; round < 20; ++round) {
    for (const std::size_t size : sizes) {
      allocator.makeAllocator(size);
      char* block = allocator.alloc(size);
      if (size == 0) {
        EXPECT_EQ(block, nullptr);
      } else {
        ASSERT_NE(block, nullptr);
        std::fill_n(block, size, 'x');
        EXPECT_EQ(block[size - 1], 'x');
      }
      EXPECT_EQ(allocator.alloc(1), nullptr);
    }
  }
}

TEST(AllocatorLifetimeTest, RepeatedConstructionAndDestruction) {
  // Каждый выход из области видимости должен освобождать буфер.
  for (int i = 0; i < 100; ++i) {
    Allocator allocator;
    allocator.makeAllocator(1024);
    char* block = allocator.alloc(1024);
    ASSERT_NE(block, nullptr);
    std::fill_n(block, 1024, 'd');
    EXPECT_EQ(block[1023], 'd');
  }
}
