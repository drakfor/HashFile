#include "Constants.hpp"
#include "IndexFile.hpp"

#include <gtest/gtest.h>

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

static auto TemporaryIndexPath() {
  char directory[] = "/tmp/IndexFileTest-XXXXXX";
  if (mkdtemp(directory) == nullptr) {
    throw std::system_error(errno, std::generic_category(), "mkdtemp");
  }

  auto cleanup = [](std::filesystem::path* path) {
    std::error_code error;
    std::filesystem::remove_all(path->parent_path(), error);
    EXPECT_FALSE(error) << error.message();
    delete path;
  };
  return std::unique_ptr<std::filesystem::path, decltype(cleanup)>(
      new std::filesystem::path(std::filesystem::path(directory) / "index"), cleanup);
}

TEST(IndexFileTest, CreatesHeaderAndOneEmptyPagePerSegment) {
  const auto path = TemporaryIndexPath();
  constexpr int segments = 3;
  constexpr int capacity = 2;
  {
    IndexFile index(path->c_str(), segments, capacity);
    EXPECT_EQ(index.Search("missing"), constants::INVALID_OFFSET);
    EXPECT_FALSE(index.Delete("missing"));
  }

  EXPECT_EQ(std::filesystem::file_size(*path),
            2 * sizeof(int) + segments * constants::PAGE_SIZE);
  std::fstream file(*path, std::ios::in | std::ios::binary);
  int stored_segments = 0;
  int stored_capacity = 0;
  ASSERT_TRUE(file.read(reinterpret_cast<char*>(&stored_segments), sizeof(int)));
  ASSERT_TRUE(file.read(reinterpret_cast<char*>(&stored_capacity), sizeof(int)));
  EXPECT_EQ(stored_segments, segments);
  EXPECT_EQ(stored_capacity, capacity);
  for (int segment = 0; segment < segments; ++segment) {
    SCOPED_TRACE(segment);
    IndexPage page(2 * sizeof(int) + segment * constants::PAGE_SIZE, capacity);
    page.ReadPage(file);
    EXPECT_EQ(page.GetNextPageOffset(), -1);
    EXPECT_EQ(page.SearchInfoByKey("missing"), constants::INVALID_OFFSET);
  }
}

TEST(IndexFileTest, NewFileRequiresPositiveSegmentCountAndPageCapacity) {
  const auto path = TemporaryIndexPath();
  EXPECT_THROW(IndexFile{path->c_str()}, std::invalid_argument);
  EXPECT_THROW(IndexFile(path->c_str(), 1), std::invalid_argument);
  for (auto [segments, capacity] : {std::pair{-1, 2}, {0, 2}, {-2, 2},
                                    {2, 0}, {2, -2}}) {
    SCOPED_TRACE(::testing::Message() << "K=" << segments << ", M=" << capacity);
    EXPECT_THROW(IndexFile(path->c_str(), segments, capacity), std::invalid_argument);
  }
  EXPECT_FALSE(std::filesystem::exists(*path));
}

TEST(IndexFileTest, ReportsOpenAndCreationErrors) {
  const auto path = TemporaryIndexPath();
  const auto directory = path->parent_path();
  EXPECT_THROW(IndexFile(directory.c_str(), 1, 1), std::runtime_error);

  const auto missing_parent = *path / "index";
  EXPECT_THROW(IndexFile(missing_parent.c_str(), 1, 1), std::runtime_error);
  EXPECT_FALSE(std::filesystem::exists(missing_parent));
}

TEST(IndexFileTest, ReopensWithMatchingOrOmittedParameters) {
  const auto path = TemporaryIndexPath();
  {
    IndexFile index(path->c_str(), 3, 2);
    index.Insert("stored", 17);
  }
  {
    IndexFile index(path->c_str());
    EXPECT_EQ(index.Search("stored"), 17u);
  }
  for (auto [segments, capacity] : {std::pair{3, 2}, {3, -1}, {-1, 2}}) {
    SCOPED_TRACE(::testing::Message() << "K=" << segments << ", M=" << capacity);
    IndexFile index(path->c_str(), segments, capacity);
    EXPECT_EQ(index.Search("stored"), 17u);
  }
}

TEST(IndexFileTest, RejectsMismatchedParametersAndPreservesExistingData) {
  const auto path = TemporaryIndexPath();
  {
    IndexFile index(path->c_str(), 3, 2);
    index.Insert("stored", 17);
  }
  for (auto [segments, capacity] : {std::pair{2, -1}, {-1, 3}, {2, 3},
                                    {0, 2}, {3, -2}}) {
    SCOPED_TRACE(::testing::Message() << "K=" << segments << ", M=" << capacity);
    EXPECT_THROW(IndexFile(path->c_str(), segments, capacity), std::runtime_error);
  }
  IndexFile index(path->c_str());
  EXPECT_EQ(index.Search("stored"), 17u);
}

TEST(IndexFileTest, RejectsAnExistingFileWithAnIncompleteHeader) {
  const auto path = TemporaryIndexPath();
  const int segments = 3;
  for (auto bytes : {std::size_t{0}, sizeof(segments)}) {
    SCOPED_TRACE(bytes);
    {
      std::ofstream file(*path, std::ios::binary | std::ios::trunc);
      ASSERT_TRUE(file.write(reinterpret_cast<const char*>(&segments), bytes));
    }
    EXPECT_THROW(IndexFile{path->c_str()}, std::runtime_error);
    EXPECT_EQ(std::filesystem::file_size(*path), bytes);
  }
}

TEST(IndexFileTest, ComparesWholeKeysAndPreservesFullWidthOffsets) {
  const auto path = TemporaryIndexPath();
  IndexFile index(path->c_str(), 1, 3);
  constexpr auto max_offset = std::numeric_limits<std::uint64_t>::max();
  char key[] = "alpha";
  index.Insert(key, max_offset);
  key[0] = 'A';
  index.Insert(key, 1);
  index.Insert("alphabet", 23);

  EXPECT_EQ(index.Search("alpha"), max_offset);
  EXPECT_EQ(index.Search("Alpha"), 1u);
  EXPECT_EQ(index.Search("alph"), constants::INVALID_OFFSET);
  EXPECT_FALSE(index.Delete("alph"));
  ASSERT_TRUE(index.Delete("alpha"));
  EXPECT_EQ(index.Search("alpha"), constants::INVALID_OFFSET);
  EXPECT_FALSE(index.Delete("alpha"));
  EXPECT_EQ(index.Search("Alpha"), 1u);
  EXPECT_EQ(index.Search("alphabet"), 23u);
}

TEST(IndexFileTest, RejectsNullKeysForAllOperations) {
  const auto path = TemporaryIndexPath();
  IndexFile index(path->c_str(), 2, 1);
  index.Insert("stored", 17);
  EXPECT_THROW(index.Insert(nullptr, 19), std::invalid_argument);
  EXPECT_THROW(index.Search(nullptr), std::invalid_argument);
  EXPECT_THROW(index.Delete(nullptr), std::invalid_argument);
  EXPECT_EQ(index.Search("stored"), 17u);
}


TEST(IndexFileTest, WritesKeysToTheirFNV1aSegments) {
  const auto path = TemporaryIndexPath();
  // Для K=3 хеш FNV-1a размещает эти ключи в сегментах 0, 1 и 2.
  const char* keys[] = {"c", "\xc3\xa9", "g"};
  {
    IndexFile index(path->c_str(), 3, 1);
    for (int i = 0; i < 3; ++i) {
      index.Insert(keys[i], i + 1);
    }
  }
  std::fstream file(*path, std::ios::in | std::ios::binary);
  for (int i = 0; i < 3; ++i) {
    SCOPED_TRACE(i);
    IndexPage page(2 * sizeof(int) + i * constants::PAGE_SIZE, 1);
    page.ReadPage(file);
    EXPECT_EQ(page.SearchInfoByKey(keys[i]), static_cast<std::uint64_t>(i + 1));
    EXPECT_EQ(page.GetNextPageOffset(), -1);
  }
}

TEST(IndexFileTest, KeepsInterleavedOverflowChainsIndependentAcrossReopens) {
  const auto path = TemporaryIndexPath();
  {
    IndexFile index(path->c_str(), 3, 1);
    // Сегмент 1: a, b, h. Сегмент 0: c, e. Сегмент 2: g.
    index.Insert("a", 11);
    index.Insert("c", 21);
    index.Insert("b", 12);
    index.Insert("e", 22);
    index.Insert("h", 13);
    index.Insert("g", 31);
  }
  const auto full_size = std::filesystem::file_size(*path);
  {
    IndexFile index(path->c_str());
    EXPECT_EQ(index.Search("b"), 12u);
    EXPECT_EQ(index.Search("e"), 22u);
    ASSERT_TRUE(index.Delete("b"));
    ASSERT_TRUE(index.Delete("e"));
    EXPECT_EQ(index.Search("h"), 13u);
    index.Insert("d", 14);  // Занимает освободившееся место в сегменте 1.
  }
  EXPECT_EQ(std::filesystem::file_size(*path), full_size);
  IndexFile index(path->c_str());
  EXPECT_EQ(index.Search("a"), 11u);
  EXPECT_EQ(index.Search("d"), 14u);
  EXPECT_EQ(index.Search("h"), 13u);
  EXPECT_EQ(index.Search("c"), 21u);
  EXPECT_EQ(index.Search("g"), 31u);
  EXPECT_EQ(index.Search("b"), constants::INVALID_OFFSET);
  EXPECT_EQ(index.Search("e"), constants::INVALID_OFFSET);
  EXPECT_FALSE(index.Delete("b"));
}

TEST(IndexFileTest, DeletesOneDuplicateAtATimeAcrossPages) {
  const auto path = TemporaryIndexPath();
  {
    IndexFile index(path->c_str(), 1, 2);
    index.Insert("duplicate", 11);
    index.Insert("duplicate", 22);
  }
  const auto one_page_size = 2 * sizeof(int) + constants::PAGE_SIZE;
  EXPECT_EQ(std::filesystem::file_size(*path), one_page_size);
  {
    IndexFile index(path->c_str());
    index.Insert("duplicate", 33);
  }
  EXPECT_EQ(std::filesystem::file_size(*path), one_page_size + constants::PAGE_SIZE);
  IndexFile index(path->c_str());
  for (auto offset : {11u, 22u, 33u}) {
    EXPECT_EQ(index.Search("duplicate"), offset);
    ASSERT_TRUE(index.Delete("duplicate"));
  }
  EXPECT_EQ(index.Search("duplicate"), constants::INVALID_OFFSET);
  EXPECT_FALSE(index.Delete("duplicate"));
  index.Insert("duplicate", 44);
  EXPECT_EQ(index.Search("duplicate"), 44u);
}

TEST(IndexFileTest, ExtendsChainWhenKeysExceedPageByteCapacity) {
  const auto path = TemporaryIndexPath();
  const std::string first(constants::PAGE_SIZE / 2, 'x');
  std::string second = first;
  second.back() = 'y';
  {
    IndexFile index(path->c_str(), 1, 3);
    index.Insert(first.c_str(), 11);
    index.Insert(second.c_str(), 22);
  }
  EXPECT_EQ(std::filesystem::file_size(*path), 2 * sizeof(int) + 2 * constants::PAGE_SIZE);
  IndexFile index(path->c_str());
  EXPECT_EQ(index.Search(first.c_str()), 11u);
  EXPECT_EQ(index.Search(second.c_str()), 22u);
  ASSERT_TRUE(index.Delete(first.c_str()));
  EXPECT_EQ(index.Search(second.c_str()), 22u);
}

TEST(IndexFileTest, AcceptsAnExactFitAndRejectsAKeyOneByteLarger) {
  const auto path = TemporaryIndexPath();
  const auto max_length =
      constants::PAGE_SIZE - sizeof(std::int64_t) - sizeof(int) - sizeof(std::uint64_t);
  const std::string exact(max_length, 'x');
  const auto too_long = exact + "x";
  {
    IndexFile index(path->c_str(), 1, 1);
    index.Insert(exact.c_str(), 11);
    EXPECT_THROW(index.Insert(too_long.c_str(), 22), page_overflow);
    index.Insert("after", 33);
  }
  IndexFile index(path->c_str());
  EXPECT_EQ(index.Search(exact.c_str()), 11u);
  EXPECT_EQ(index.Search(too_long.c_str()), constants::INVALID_OFFSET);
  EXPECT_FALSE(index.Delete(too_long.c_str()));
  EXPECT_EQ(index.Search("after"), 33u);
}
