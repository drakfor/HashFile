#include "Constants.hpp"
#include "Exceptions.hpp"
#include "HashFile.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;
using Value = HashFile::Value;

class HashFileTest : public ::testing::Test {
 protected:
  void SetUp() override {
    char temp[] = "/tmp/HashFileTest-XXXXXX";
    ASSERT_NE(mkdtemp(temp), nullptr);
    directory = temp;
    indexPath = (directory / "index").string();
    dataPath = (directory / "data").string();
  }

  void TearDown() override {
    if (directory.empty()) {
      return;
    }
    std::error_code error;
    fs::remove_all(directory, error);
    EXPECT_FALSE(error) << error.message();
  }

  fs::path directory;
  std::string indexPath;
  std::string dataPath;
};

TEST_F(HashFileTest, CreatesBothFilesAndReportsMissingKeys) {
  HashFile file(indexPath.c_str(), dataPath.c_str(), 3, 2);
  EXPECT_TRUE(fs::is_regular_file(indexPath));
  EXPECT_TRUE(fs::is_regular_file(dataPath));
  const std::string key = "missing";
  EXPECT_FALSE(file.Contains(key));
  EXPECT_FALSE(file.Contains(key.c_str()));
  EXPECT_EQ(file.Search(key), std::nullopt);
  EXPECT_EQ(file.Search(key.c_str()), std::nullopt);
  EXPECT_FALSE(file.Delete(key));
  EXPECT_FALSE(file.Delete(key.c_str()));
}

TEST_F(HashFileTest, RejectsInvalidCreationParametersBeforeCreatingFiles) {
  EXPECT_THROW(HashFile(indexPath, dataPath), std::invalid_argument);
  for (auto [k, m] : {std::pair{0, 2}, {2, 0}, {-1, 2}, {2, -1}}) {
    SCOPED_TRACE(::testing::Message() << "K=" << k << ", M=" << m);
    EXPECT_THROW(HashFile(indexPath, dataPath, k, m), std::invalid_argument);
    EXPECT_FALSE(fs::exists(indexPath));
    EXPECT_FALSE(fs::exists(dataPath));
  }
}

TEST_F(HashFileTest, ReportsOpenErrorsForEitherFile) {
  const auto invalidPath = directory.string();
  EXPECT_THROW(HashFile(invalidPath, dataPath, 1, 2), std::runtime_error);
  EXPECT_FALSE(fs::exists(dataPath));
  EXPECT_THROW(HashFile(indexPath, invalidPath, 1, 2), std::runtime_error);
}

TEST_F(HashFileTest, RejectsMismatchedParametersAndPreservesExistingRecords) {
  {
    HashFile file(indexPath, dataPath, 3, 2);
    file.Insert("kept", 42);
  }
  EXPECT_THROW(HashFile(indexPath, dataPath, 4, 2), std::runtime_error);
  EXPECT_THROW(HashFile(indexPath, dataPath, 3, 1), std::runtime_error);
  for (auto [k, m] : {std::pair{3, 2}, {3, -1}, {-1, 2}, {-1, -1}}) {
    const HashFile file(indexPath, dataPath, k, m);
    EXPECT_EQ(file.Search("kept"), Value{42});
  }
}

TEST_F(HashFileTest, PreservesAllValueTypesAndDistinguishesEmptyValuesFromMissing) {
  const std::vector<std::pair<std::string, Value>> records = {
      {"zero", 0}, {"min", std::numeric_limits<int>::min()},
      {"double", -1.25}, {"max", std::numeric_limits<double>::max()},
      {"yes", true}, {"no", false}, {"empty", std::string{}},
      {"binary", std::string("a\0b\0", 4)}, {"ключ", std::string("значение")},
      {"long", std::string(70000, 'x')}};
  {
    HashFile file(indexPath, dataPath, 3, 2);
    for (const auto& [key, value] : records) {
      SCOPED_TRACE(key);
      file.Insert(key, value);
      EXPECT_TRUE(file.Contains(key.c_str()));
      EXPECT_EQ(file.Search(key.c_str()), value);
    }
  }

  const HashFile reopened(indexPath.c_str(), dataPath.c_str());
  for (const auto& [key, value] : records) {
    SCOPED_TRACE(key);
    EXPECT_TRUE(reopened.Contains(key));
    EXPECT_EQ(reopened.Search(key), value);
  }
  EXPECT_EQ(reopened.Search("absent"), std::nullopt);
}

TEST_F(HashFileTest, CopiesCallerBuffersAndMatchesEntireCaseSensitiveKeys) {
  HashFile file(indexPath, dataPath, 1, 2);
  char key[] = "name";
  std::string value = "original";
  file.Insert(key, value);
  key[0] = 'N';
  value = "changed";
  EXPECT_FALSE(file.Contains(key));
  file.Insert(key, value);
  file.Insert("names", 3);

  EXPECT_EQ(file.Search("name"), Value{std::string("original")});
  EXPECT_EQ(file.Search("Name"), Value{std::string("changed")});
  EXPECT_EQ(file.Search("names"), Value{3});
  EXPECT_FALSE(file.Contains("nam"));
  EXPECT_FALSE(file.Delete("NAME"));
}

TEST_F(HashFileTest, RejectsInvalidKeysForEveryOperationWithoutChangingData) {
  HashFile file(indexPath, dataPath, 1, 2);
  file.Insert("key", 7);
  const auto size = fs::file_size(dataPath);
  auto check = [&](const auto& key) {
    EXPECT_THROW(file.Contains(key), std::invalid_argument);
    EXPECT_THROW(file.Search(key), std::invalid_argument);
    EXPECT_THROW(file.Insert(key, 11), std::invalid_argument);
    EXPECT_THROW(file.Delete(key), std::invalid_argument);
  };
  check(static_cast<const char*>(nullptr));
  check("");
  check(std::string{});
  check(std::string("\0key", 4));
  check(std::string("key\0suffix", 10));
  check(std::string("key\0", 4));
  EXPECT_EQ(file.Search("key"), Value{7});
  EXPECT_EQ(fs::file_size(dataPath), size);
}

TEST_F(HashFileTest, DuplicateInOverflowPageDoesNotOverwriteOrAppendData) {
  const std::string key = "duplicate";
  {
    HashFile file(indexPath, dataPath, 1, 1);
    file.Insert("first", 1);
    file.Insert(key, false);
    const auto size = fs::file_size(dataPath);
    EXPECT_THROW(file.Insert(key.c_str(), 22), std::invalid_argument);
    EXPECT_THROW(file.Insert(key, std::string("new")), std::invalid_argument);
    EXPECT_EQ(fs::file_size(dataPath), size);
    EXPECT_EQ(file.Search(key), Value{false});
  }
  HashFile reopened(indexPath, dataPath);
  EXPECT_THROW(reopened.Insert(key, 3.5), std::invalid_argument);
  EXPECT_EQ(reopened.Search(key), Value{false});
  EXPECT_EQ(reopened.Search("first"), Value{1});
}

TEST_F(HashFileTest, DeletePersistsAndAllowsReinsertionWithAnotherType) {
  const std::string key = "replace";
  {
    HashFile file(indexPath, dataPath, 1, 2);
    file.Insert(key, 21);
    file.Insert("other", 21);
    ASSERT_TRUE(file.Delete(key));
    EXPECT_FALSE(file.Contains(key));
    EXPECT_EQ(file.Search(key), std::nullopt);
    EXPECT_FALSE(file.Delete(key.c_str()));
    EXPECT_EQ(file.Search("other"), Value{21});
  }
  {
    HashFile file(indexPath, dataPath);
    EXPECT_FALSE(file.Contains(key));
    file.Insert(key.c_str(), std::string("replacement"));
  }
  const HashFile file(indexPath, dataPath);
  EXPECT_EQ(file.Search(key), Value{std::string("replacement")});
  EXPECT_EQ(file.Search("other"), Value{21});
}

TEST_F(HashFileTest, ReusesDataAndIndexSpaceAfterReopen) {
  {
    HashFile file(indexPath, dataPath, 1, 1);
    file.Insert("old", 1.5);
    file.Insert("kept", 17);
    ASSERT_TRUE(file.Delete("old"));
  }
  const auto indexSize = fs::file_size(indexPath);
  const auto dataSize = fs::file_size(dataPath);
  {
    HashFile file(indexPath, dataPath);
    file.Insert("new", 3.5);
  }
  EXPECT_EQ(fs::file_size(indexPath), indexSize);
  EXPECT_EQ(fs::file_size(dataPath), dataSize);
  const HashFile file(indexPath, dataPath);
  EXPECT_EQ(file.Search("old"), std::nullopt);
  EXPECT_EQ(file.Search("new"), Value{3.5});
  EXPECT_EQ(file.Search("kept"), Value{17});
}

TEST_F(HashFileTest, KeepsCollidingKeysReachableAfterDeletingAcrossPages) {
  // Единственный сегмент и две записи на страницу гарантируют цепочку из 4 страниц.
  const auto key = [](int i) { return "key-" + std::to_string(i); };
  {
    HashFile file(indexPath, dataPath, 1, 2);
    for (int i = 0; i < 8; ++i) {
      file.Insert(key(i), i);
    }
    for (int i : {0, 2, 3, 7}) {
      ASSERT_TRUE(file.Delete(key(i))) << i;
    }
    EXPECT_EQ(file.Search(key(6)), Value{6});
  }
  {
    HashFile file(indexPath, dataPath);
    for (int i : {0, 2, 3, 7}) {
      EXPECT_FALSE(file.Contains(key(i))) << i;
      file.Insert(key(i + 10), -i);
    }
  }
  const HashFile file(indexPath, dataPath);
  for (int i : {0, 2, 3, 7}) {
    EXPECT_EQ(file.Search(key(i)), std::nullopt) << i;
    EXPECT_EQ(file.Search(key(i + 10)), Value{-i}) << i;
  }
  for (int i : {1, 4, 5, 6}) {
    EXPECT_EQ(file.Search(key(i)), Value{i}) << i;
  }
}

TEST_F(HashFileTest, RollsBackDataAllocationWhenKeyDoesNotFitOnPage) {
  const auto maxLength = constants::PAGE_SIZE - sizeof(std::int64_t)
                         - sizeof(int) - sizeof(std::uint64_t);
  const std::string exact(maxLength, 'x');
  const auto tooLong = exact + 'y';
  {
    HashFile file(indexPath, dataPath, 1, 1);
    file.Insert(exact, 11);
    EXPECT_THROW(file.Insert(tooLong, 22), page_overflow);
    EXPECT_FALSE(file.Contains(tooLong));
    EXPECT_EQ(file.Search(exact), Value{11});
  }
  // После отката следующая запись того же размера не должна увеличивать файл.
  const auto size = fs::file_size(dataPath);
  {
    HashFile file(indexPath, dataPath);
    file.Insert("after", 33);
    EXPECT_EQ(fs::file_size(dataPath), size);
  }
  const HashFile file(indexPath, dataPath);
  EXPECT_EQ(file.Search(tooLong), std::nullopt);
  EXPECT_EQ(file.Search(exact), Value{11});
  EXPECT_EQ(file.Search("after"), Value{33});
}

TEST_F(HashFileTest, RejectsTruncatedDataHeaderWithoutChangingIndex) {
  {
    HashFile file(indexPath, dataPath, 1, 2);
    file.Insert("key", 17);
  }
  const auto indexSize = fs::file_size(indexPath);
  fs::resize_file(dataPath, 1);
  EXPECT_THROW(HashFile(indexPath, dataPath), std::runtime_error);
  EXPECT_EQ(fs::file_size(dataPath), 1u);
  EXPECT_EQ(fs::file_size(indexPath), indexSize);
}

TEST_F(HashFileTest, SearchReportsTruncatedValueInsteadOfMissingKey) {
  {
    HashFile file(indexPath, dataPath, 1, 2);
    file.Insert("intact", 7);
    file.Insert("broken", std::string("payload"));
  }
  fs::resize_file(dataPath, fs::file_size(dataPath) - 1);
  const HashFile file(indexPath, dataPath);
  EXPECT_EQ(file.Search("intact"), Value{7});
  EXPECT_TRUE(file.Contains("broken"));
  EXPECT_THROW(file.Search("broken"), std::runtime_error);
  EXPECT_EQ(file.Search("missing"), std::nullopt);
}

}  // namespace
