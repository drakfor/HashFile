#include "DataFile.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {

namespace fs = std::filesystem;
using Value = DataFile::Value;
constexpr auto kStringHeader = sizeof(std::uint8_t) + sizeof(std::uint32_t);

class DataFileTest : public ::testing::Test {
 protected:
  void SetUp() override {
    char directory[] = "/tmp/DataFileTest-XXXXXX";
    ASSERT_NE(mkdtemp(directory), nullptr);
    path = fs::path(directory) / "data";
  }

  void TearDown() override {
    if (path.empty()) {
      return;
    }
    std::error_code error;
    fs::remove_all(path.parent_path(), error);
    EXPECT_FALSE(error) << error.message();
  }

  fs::path path;
};

TEST_F(DataFileTest, CreatesHeaderAndAppendsPackedRecords) {
  DataFile file(path.c_str());
  const auto start = fs::file_size(path);
  ASSERT_EQ(start, 4100u);
  EXPECT_EQ(file.Write(17), start);
  const auto second = start + 1 + sizeof(int);
  EXPECT_EQ(file.Write(false), second);
  const auto third = second + 1 + sizeof(bool);
  EXPECT_EQ(file.Write(std::string("abc")), third);
  const auto fourth = third + kStringHeader + 3;
  EXPECT_EQ(file.Write(-0.5), fourth);
  EXPECT_EQ(fs::file_size(path), fourth + 1 + sizeof(double));
}

TEST_F(DataFileTest, PreservesTypesAndBoundaryValuesAcrossReopen) {
  const std::vector<Value> values = {
      std::numeric_limits<int>::min(), 0, std::numeric_limits<int>::max(),
      std::numeric_limits<double>::lowest(), 0.0, 1.25,
      std::numeric_limits<double>::max(), true, false,
      std::string{}, std::string("Привет"), std::string("a\0b\0", 4),
      std::string(70000, 'x')};
  std::vector<std::uint64_t> positions;
  {
    DataFile file(path.c_str());
    for (const auto& value : values) {
      positions.push_back(file.Write(value));
      ASSERT_EQ(file.Read(positions.back()), value);
    }
  }

  const auto end = fs::file_size(path);
  DataFile reopened(path.c_str());
  for (std::size_t i = values.size(); i > 0; --i) {
    SCOPED_TRACE(i - 1);
    EXPECT_EQ(reopened.Read(positions[i - 1]), values[i - 1]);
  }
  EXPECT_EQ(reopened.Write(42), end);
  EXPECT_EQ(reopened.Read(end), Value{42});
}

TEST_F(DataFileTest, RejectsDirectoryAndMissingParent) {
  const auto directory = path.parent_path();
  EXPECT_THROW(DataFile{directory.c_str()}, std::runtime_error);
  const auto missing = path / "missing";
  EXPECT_THROW(DataFile{missing.c_str()}, std::runtime_error);
  EXPECT_FALSE(fs::exists(missing));
}

TEST_F(DataFileTest, RejectsIncompleteHeaderWithoutOverwritingFile) {
  { DataFile file(path.c_str()); }
  const auto header = fs::file_size(path);
  for (auto bytes : {header - 1, std::uintmax_t{0}}) {
    SCOPED_TRACE(bytes);
    fs::resize_file(path, bytes);
    EXPECT_THROW(DataFile{path.c_str()}, std::runtime_error);
    EXPECT_EQ(fs::file_size(path), bytes);
  }
}

TEST_F(DataFileTest, ProtectsServiceOffsetsFromReadAndDelete) {
  DataFile file(path.c_str());
  const auto pos = file.Write(12);
  for (auto offset : {std::uint64_t{0}, pos - 1}) {
    SCOPED_TRACE(offset);
    EXPECT_THROW(file.Read(offset), std::runtime_error);
    EXPECT_THROW(file.Delete(offset), std::runtime_error);
  }
  EXPECT_EQ(file.Read(pos), Value{12});
  EXPECT_GT(file.Write(13), pos);
}

TEST_F(DataFileTest, RejectsReadAndDeleteAtOrBeyondEnd) {
  { DataFile file(path.c_str()); }
  const auto end = fs::file_size(path);
  for (auto offset : {end, end + 100}) {
    SCOPED_TRACE(offset);
    EXPECT_THROW(DataFile(path.c_str()).Read(offset), std::runtime_error);
    EXPECT_THROW(DataFile(path.c_str()).Delete(offset), std::runtime_error);
    EXPECT_EQ(fs::file_size(path), end);
  }
}

TEST_F(DataFileTest, RejectsUnknownTypeWithoutDamagingNextRecord) {
  std::uint64_t bad, good;
  {
    DataFile file(path.c_str());
    bad = file.Write(123);
    good = file.Write(true);
  }
  {
    std::fstream raw(path, std::ios::binary | std::ios::in | std::ios::out);
    ASSERT_TRUE(raw.seekp(bad).put(static_cast<char>(0xff)));
  }
  DataFile file(path.c_str());
  EXPECT_THROW(file.Read(bad), std::runtime_error);
  EXPECT_THROW(file.Delete(bad), std::runtime_error);
  EXPECT_EQ(file.Read(good), Value{true});
}

TEST_F(DataFileTest, RejectsTruncatedScalarLengthAndStringPayload) {
  std::uint64_t scalar, str;
  {
    DataFile file(path.c_str());
    scalar = file.Write(1.5);
    str = file.Write(std::string("abc"));
  }
  fs::resize_file(path, str + kStringHeader + 2);
  EXPECT_THROW(DataFile(path.c_str()).Read(str), std::runtime_error);
  fs::resize_file(path, str + kStringHeader - 1);
  EXPECT_THROW(DataFile(path.c_str()).Read(str), std::runtime_error);
  fs::resize_file(path, str - 1);
  EXPECT_THROW(DataFile(path.c_str()).Read(scalar), std::runtime_error);
}

TEST_F(DataFileTest, ReusesDeletedBoolExactlyOnceAndPreservesNeighbors) {
  DataFile file(path.c_str());
  const auto left = file.Write(10);
  const auto middle = file.Write(false);
  const auto right = file.Write(std::string("right"));
  const auto end = fs::file_size(path);

  ASSERT_TRUE(file.Delete(middle));
  EXPECT_FALSE(file.Delete(middle));
  EXPECT_EQ(file.Write(true), middle);
  EXPECT_EQ(fs::file_size(path), end);
  EXPECT_EQ(file.Write(false), end);
  EXPECT_EQ(file.Read(left), Value{10});
  EXPECT_EQ(file.Read(middle), Value{true});
  EXPECT_EQ(file.Read(right), Value{std::string("right")});
}

TEST_F(DataFileTest, AppendsOversizedRecordAndUsesSmallestSuitableHole) {
  DataFile file(path.c_str());
  const auto large = file.Write(std::string(30, 'a'));
  const auto separator = file.Write(42);
  const auto small = file.Write(std::string(10, 'b'));
  const auto end = fs::file_size(path);
  ASSERT_TRUE(file.Delete(large));
  ASSERT_TRUE(file.Delete(small));

  EXPECT_EQ(file.Write(std::string(31, 'c')), end);
  EXPECT_EQ(file.Write(std::string(8, 'd')), small);
  EXPECT_EQ(file.Write(std::string(30, 'e')), large);
  EXPECT_EQ(file.Read(separator), Value{42});
  EXPECT_EQ(file.Read(end), Value{std::string(31, 'c')});
  EXPECT_EQ(file.Read(small), Value{std::string(8, 'd')});
  EXPECT_EQ(file.Read(large), Value{std::string(30, 'e')});
}

TEST_F(DataFileTest, MergesThreeDeletedRecordsAndRejectsOverlappingDeletes) {
  DataFile file(path.c_str());
  const auto first = file.Write(std::string("abc"));
  const auto middle = file.Write(true);
  const auto last = file.Write(3.25);
  const auto next = file.Write(99);
  const auto end = fs::file_size(path);

  ASSERT_TRUE(file.Delete(last));
  ASSERT_TRUE(file.Delete(first));
  ASSERT_TRUE(file.Delete(middle));
  EXPECT_FALSE(file.Delete(middle));
  EXPECT_FALSE(file.Delete(last));

  const std::string replacement(next - first - kStringHeader, 'x');
  ASSERT_EQ(file.Write(replacement), first);
  EXPECT_EQ(file.Read(first), Value{replacement});
  EXPECT_EQ(file.Read(next), Value{99});
  EXPECT_EQ(fs::file_size(path), end);
}

TEST_F(DataFileTest, PersistsDeletionSplitAndExhaustionAcrossReopens) {
  std::uint64_t start, next, end;
  const auto firstSize = 1 + sizeof(double);
  {
    DataFile file(path.c_str());
    start = file.Write(std::string(firstSize, 'x'));
    next = file.Write(false);
    end = fs::file_size(path);
    ASSERT_TRUE(file.Delete(start));
  }
  {
    DataFile file(path.c_str());
    ASSERT_EQ(file.Write(2.75), start);
  }
  {
    DataFile file(path.c_str());
    ASSERT_EQ(file.Write(std::string{}), start + firstSize);
    EXPECT_EQ(fs::file_size(path), end);
  }
  DataFile file(path.c_str());
  EXPECT_EQ(file.Write(11), end);
  EXPECT_EQ(file.Read(start), Value{2.75});
  EXPECT_EQ(file.Read(start + firstSize), Value{std::string{}});
  EXPECT_EQ(file.Read(next), Value{false});
}

TEST_F(DataFileTest, FailedDeleteAtCapacityPreservesRecordAndFreeList) {
  constexpr std::size_t capacity = 256;
  std::vector<std::uint64_t> positions;
  {
    DataFile file(path.c_str());
    for (std::size_t i = 0; i <= capacity; ++i) {
      positions.push_back(file.Write(static_cast<int>(i)));
      file.Write(true);  // Разделяем блоки, чтобы они не сливались.
    }
    for (std::size_t i = 0; i < capacity; ++i) {
      ASSERT_TRUE(file.Delete(positions[i])) << i;
    }
    EXPECT_FALSE(file.Delete(positions.back()));
  }

  DataFile file(path.c_str());
  EXPECT_EQ(file.Read(positions.back()), Value{static_cast<int>(capacity)});
  ASSERT_EQ(file.Write(-1), positions.front());
  ASSERT_TRUE(file.Delete(positions.back()));
  EXPECT_EQ(file.Read(positions.front()), Value{-1});
}

}  // namespace
