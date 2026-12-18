#include "DataFile.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

using FreeBlockManager = DataFile::FreeBlockManager;
constexpr std::size_t kCapacity = 256;
constexpr std::size_t kHeaderSize =
    sizeof(std::uint32_t) + kCapacity * 2 * sizeof(std::uint64_t);

TEST(FreeBlockManagerTest, StartsEmptyAndRejectsZeroSizes) {
  FreeBlockManager blocks;
  EXPECT_TRUE(blocks.is_empty());
  EXPECT_FALSE(blocks.is_full());
  EXPECT_FALSE(blocks.Allocate(1));
  EXPECT_FALSE(blocks.AddBlock(100, 0));
  EXPECT_TRUE(blocks.is_empty());

  ASSERT_TRUE(blocks.AddBlock(100, 10));
  EXPECT_FALSE(blocks.is_empty());
  EXPECT_FALSE(blocks.Allocate(0));
  EXPECT_EQ(blocks.Allocate(10), 100u);
  EXPECT_TRUE(blocks.is_empty());
}

TEST(FreeBlockManagerTest, RejectsOverlapsWithoutChangingEitherBlock) {
  FreeBlockManager blocks;
  ASSERT_TRUE(blocks.AddBlock(100, 20));
  ASSERT_TRUE(blocks.AddBlock(140, 20));

  EXPECT_FALSE(blocks.AddBlock(100, 20));  // Повторное освобождение.
  EXPECT_FALSE(blocks.AddBlock(105, 5));   // Внутри первого блока.
  EXPECT_FALSE(blocks.AddBlock(90, 40));   // Накрывает первый блок.
  EXPECT_FALSE(blocks.AddBlock(119, 5));   // Пересекает левый край промежутка.
  EXPECT_FALSE(blocks.AddBlock(135, 6));   // Пересекает правый край.
  EXPECT_FALSE(blocks.AddBlock(110, 40));  // Пересекает оба блока.
  EXPECT_FALSE(blocks.AddBlock(120, 21));  // Слева примыкает, справа пересекает.

  EXPECT_EQ(blocks.Allocate(20), 100u);
  EXPECT_EQ(blocks.Allocate(20), 140u);
  EXPECT_TRUE(blocks.is_empty());
}

TEST(FreeBlockManagerTest, MergesAdjacentBlocksInBothDirections) {
  FreeBlockManager blocks;
  ASSERT_TRUE(blocks.AddBlock(110, 10));
  ASSERT_TRUE(blocks.AddBlock(120, 3));
  ASSERT_TRUE(blocks.AddBlock(105, 5));
  EXPECT_EQ(blocks.Allocate(18), 105u);
  EXPECT_TRUE(blocks.is_empty());
}

TEST(FreeBlockManagerTest, BridgesTwoNeighborsButKeepsGaps) {
  FreeBlockManager blocks;
  ASSERT_TRUE(blocks.AddBlock(131, 10));
  ASSERT_TRUE(blocks.AddBlock(100, 10));
  ASSERT_TRUE(blocks.AddBlock(120, 10));
  EXPECT_FALSE(blocks.Allocate(11));

  ASSERT_TRUE(blocks.AddBlock(110, 10));
  EXPECT_FALSE(blocks.Allocate(31));
  EXPECT_EQ(blocks.Allocate(30), 100u);
  EXPECT_EQ(blocks.Allocate(10), 131u);
  EXPECT_TRUE(blocks.is_empty());
}

TEST(FreeBlockManagerTest, PrefersExactFitThenSmallestSufficientBlock) {
  FreeBlockManager blocks;
  ASSERT_TRUE(blocks.AddBlock(100, 40));
  ASSERT_TRUE(blocks.AddBlock(200, 8));
  ASSERT_TRUE(blocks.AddBlock(300, 25));
  ASSERT_TRUE(blocks.AddBlock(400, 20));

  EXPECT_EQ(blocks.Allocate(20), 400u);
  EXPECT_EQ(blocks.Allocate(20), 300u);
  EXPECT_EQ(blocks.Allocate(5), 320u);
  EXPECT_EQ(blocks.Allocate(8), 200u);
  EXPECT_EQ(blocks.Allocate(40), 100u);
  EXPECT_TRUE(blocks.is_empty());
}

TEST(FreeBlockManagerTest, BreaksTiesByOffsetRegardlessOfInsertionOrder) {
  FreeBlockManager blocks;
  ASSERT_TRUE(blocks.AddBlock(300, 10));
  ASSERT_TRUE(blocks.AddBlock(100, 10));
  ASSERT_TRUE(blocks.AddBlock(200, 10));
  EXPECT_EQ(blocks.Allocate(6), 100u);
  EXPECT_EQ(blocks.Allocate(10), 200u);
  EXPECT_EQ(blocks.Allocate(10), 300u);
  EXPECT_TRUE(blocks.is_empty());
}

TEST(FreeBlockManagerTest, DiscardsRemaindersBelowFiveAndKeepsFiveBytes) {
  for (std::uint64_t rest = 0; rest <= 5; ++rest) {
    SCOPED_TRACE(rest);
    FreeBlockManager blocks;
    ASSERT_TRUE(blocks.AddBlock(100, 10 + rest));
    EXPECT_EQ(blocks.Allocate(10), 100u);
    if (rest < 5) {
      EXPECT_TRUE(blocks.is_empty());
      EXPECT_FALSE(blocks.Allocate(1));
    } else {
      EXPECT_EQ(blocks.Allocate(5), 110u);
      EXPECT_TRUE(blocks.is_empty());
    }
  }
}

TEST(FreeBlockManagerTest, AdvancesOffsetOnEachSplitAndCanMergeTheRemainder) {
  FreeBlockManager blocks;
  ASSERT_TRUE(blocks.AddBlock(100, 30));
  EXPECT_EQ(blocks.Allocate(7), 100u);
  EXPECT_EQ(blocks.Allocate(8), 107u);
  EXPECT_FALSE(blocks.Allocate(16));
  ASSERT_TRUE(blocks.AddBlock(107, 8));
  EXPECT_EQ(blocks.Allocate(23), 107u);
  EXPECT_TRUE(blocks.is_empty());
}

TEST(FreeBlockManagerTest, FullTableAcceptsMergesAndReleasesSlots) {
  FreeBlockManager blocks;
  for (std::size_t i = kCapacity; i > 0; --i) {
    ASSERT_FALSE(blocks.is_full());
    ASSERT_TRUE(blocks.AddBlock(i * 20, 10)) << i;
  }
  ASSERT_TRUE(blocks.is_full());
  EXPECT_FALSE(blocks.AddBlock(10000, 10));
  ASSERT_TRUE(blocks.AddBlock(15, 5));
  EXPECT_TRUE(blocks.is_full());
  ASSERT_TRUE(blocks.AddBlock(30, 10));
  EXPECT_FALSE(blocks.is_full());
  ASSERT_TRUE(blocks.AddBlock(10000, 10));
  EXPECT_TRUE(blocks.is_full());

  EXPECT_EQ(blocks.Allocate(35), 15u);
  EXPECT_FALSE(blocks.is_full());
  for (std::size_t i = 3; i <= kCapacity; ++i) {
    EXPECT_EQ(blocks.Allocate(10), i * 20) << i;
  }
  EXPECT_EQ(blocks.Allocate(10), 10000u);
  EXPECT_TRUE(blocks.is_empty());
}

TEST(FreeBlockManagerTest, EmptyHeaderResetsPreviouslyPopulatedManager) {
  std::stringstream stream;
  FreeBlockManager{}.Save(stream);
  EXPECT_EQ(stream.str(), std::string(kHeaderSize, '\0'));

  FreeBlockManager blocks;
  ASSERT_TRUE(blocks.AddBlock(100, 10));
  blocks.Load(stream);
  EXPECT_TRUE(blocks.is_empty());
  EXPECT_FALSE(blocks.Allocate(1));
}

TEST(FreeBlockManagerTest, RoundTripsSplitBlocksWith64BitOffsetsAndSizes) {
  constexpr std::uint64_t large = (1ULL << 32) + 17;
  FreeBlockManager original;
  ASSERT_TRUE(original.AddBlock(large, large));
  ASSERT_TRUE(original.AddBlock(100, 10));
  ASSERT_EQ(original.Allocate(12), large);

  std::stringstream stream;
  original.Save(stream);
  ASSERT_EQ(stream.str().size(), kHeaderSize);
  FreeBlockManager restored;
  restored.Load(stream);
  EXPECT_EQ(restored.Allocate(10), 100u);
  EXPECT_EQ(restored.Allocate(large - 12), large + 12);
  EXPECT_TRUE(restored.is_empty());
}

TEST(FreeBlockManagerTest, RejectsTruncatedHeadersAndExcessiveCount) {
  for (auto length : {std::size_t{0}, sizeof(std::size_t) - 1,
                      sizeof(std::size_t), kHeaderSize - 1}) {
    SCOPED_TRACE(length);
    std::istringstream input(std::string(length, '\0'));
    FreeBlockManager blocks;
    EXPECT_THROW(blocks.Load(input), std::runtime_error);
  }

  std::stringstream input;
  const std::size_t count = kCapacity + 1;
  input.write(reinterpret_cast<const char*>(&count), sizeof(count));
  input << std::string(kHeaderSize - sizeof(count), '\0');
  FreeBlockManager blocks;
  EXPECT_THROW(blocks.Load(input), std::runtime_error);
}

TEST(FreeBlockManagerTest, ReportsOutputStreamFailure) {
  std::ostringstream output;
  output.setstate(std::ios::badbit);
  FreeBlockManager blocks;
  EXPECT_THROW(blocks.Save(output), std::runtime_error);
}

}  // namespace
