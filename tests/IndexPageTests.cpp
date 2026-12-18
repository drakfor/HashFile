#include "IndexPage.hpp"

#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include "Constants.hpp"


const int PAGE_SIZE = constants::PAGE_SIZE;


TEST(IndexPageTest, NewPageIsEmptyAndHasNoSuccessor) {
  IndexPage page(0, 3);
  char key[] = "missing";

  EXPECT_EQ(page.GetNextPageOffset(), -1);
  EXPECT_FALSE(page.is_full_filled_by_object());
  EXPECT_EQ(page.SearchInfoByKey(key), 0ULL);
  EXPECT_FALSE(page.DeleteByKey(key));
}


TEST(IndexPageTest, StoresACopyOfTheKeyAndTheFullDataOffset) {
  IndexPage page(0, 2);
  char buffer[] = "first";
  char original[] = "first";
  const auto offset = (1ULL << 32) + 17;

  page.AddElem(buffer, offset);
  buffer[0] = 'F';
  page.AddElem(buffer, 23);

  EXPECT_EQ(page.SearchInfoByKey(original), offset);
  EXPECT_EQ(page.SearchInfoByKey(buffer), 23ULL);
}


TEST(IndexPageTest, DeletesOnlyTheFirstMatchingRecord) {
  IndexPage page(0, 3);
  char key[] = "duplicate";
  char other[] = "other";
  page.AddElem(key, 11);
  page.AddElem(key, 22);
  page.AddElem(other, 33);

  ASSERT_TRUE(page.DeleteByKey(key));
  EXPECT_EQ(page.SearchInfoByKey(key), 22ULL);
  EXPECT_EQ(page.SearchInfoByKey(other), 33ULL);
  ASSERT_TRUE(page.DeleteByKey(key));
  EXPECT_EQ(page.SearchInfoByKey(key), 0ULL);
  EXPECT_FALSE(page.DeleteByKey(key));
}


TEST(IndexPageTest, EnforcesRecordLimitAndReusesDeletedSlot) {
  IndexPage page(0, 2);
  char first[] = "first";
  char second[] = "second";
  char third[] = "third";

  page.AddElem(first, 1);
  ASSERT_FALSE(page.is_full_filled_by_object());
  page.AddElem(second, 2);
  ASSERT_TRUE(page.is_full_filled_by_object());
  EXPECT_THROW(page.AddElem(third, 3), page_overflow);
  EXPECT_EQ(page.SearchInfoByKey(third), 0ULL);

  ASSERT_TRUE(page.DeleteByKey(first));
  ASSERT_FALSE(page.is_full_filled_by_object());
  page.AddElem(third, 3);
  EXPECT_EQ(page.SearchInfoByKey(second), 2ULL);
  EXPECT_EQ(page.SearchInfoByKey(third), 3ULL);
}


TEST(IndexPageTest, AcceptsAnExactFitAndReclaimsBytesAfterDeletion) {
  IndexPage page(0, 3);
  const auto max_key_size =
      PAGE_SIZE - sizeof(long long) - sizeof(int) - sizeof(unsigned long long);
  std::string exact_fit(max_key_size, 'x');
  std::string one_byte_over(max_key_size + 1, 'y');
  char small[] = "a";

  EXPECT_FALSE(page.is_full_filled_by_memory(exact_fit.data(), 1));
  EXPECT_TRUE(page.is_full_filled_by_memory(one_byte_over.data(), 2));
  ASSERT_THROW(page.AddElem(one_byte_over.data(), 2), page_overflow);

  page.AddElem(exact_fit.data(), 1);
  EXPECT_TRUE(page.is_full_filled_by_memory(small, 3));
  EXPECT_THROW(page.AddElem(small, 3), page_overflow);
  EXPECT_EQ(page.SearchInfoByKey(exact_fit.data()), 1ULL);
  ASSERT_TRUE(page.DeleteByKey(exact_fit.data()));
  EXPECT_FALSE(page.is_full_filled_by_memory(exact_fit.data(), 1));
}


TEST(IndexPageTest, RejectsFailedInputAndOutputStreams) {
  IndexPage page(0, 2);
  std::fstream file;
  file.setstate(std::ios::failbit);

  EXPECT_THROW(page.ReadPage(file), std::runtime_error);
  EXPECT_THROW(page.WritePage(file), std::runtime_error);
}


static std::fstream OpenTemporaryIndexFile() {
  char path[] = "/tmp/IndexPageTest-XXXXXX";
  const int fd = mkstemp(path);
  if (fd == -1) {
    throw std::runtime_error("Cannot create temporary index file");
  }

  std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
  close(fd);
  EXPECT_EQ(std::remove(path), 0);
  if (!file.is_open()) {
    throw std::runtime_error("Cannot open temporary index file");
  }
  return file;
}


TEST(IndexPageFileTest, WritesOnlyWithinThePageAndRestoresWritePosition) {
  auto file = OpenTemporaryIndexFile();
  IndexPage page(PAGE_SIZE, 2);
  file.seekp(PAGE_SIZE - 1);
  file.put('L');
  file.seekp(2 * PAGE_SIZE);
  file.put('R');
  file.seekp(7);

  page.WritePage(file);
  ASSERT_TRUE(file.good());
  EXPECT_EQ(file.tellp(), std::streampos(7));
  file.seekg(PAGE_SIZE - 1);
  EXPECT_EQ(file.get(), 'L');
  file.seekg(2 * PAGE_SIZE);
  EXPECT_EQ(file.get(), 'R');
}


TEST(IndexPageFileTest, ReadsAnEmptyPageOverExistingRecords) {
  auto file = OpenTemporaryIndexFile();
  const long long next_page = 3 * PAGE_SIZE;
  const std::string padding(PAGE_SIZE - sizeof(next_page), '\0');
  file.seekp(PAGE_SIZE);
  file.write(reinterpret_cast<const char*>(&next_page), sizeof(next_page));
  file.write(padding.data(), padding.size());
  file.seekg(5);
  ASSERT_TRUE(file.good());

  IndexPage page(PAGE_SIZE, 2);
  char stale[] = "stale";
  page.AddElem(stale, 11);
  page.ReadPage(file);

  ASSERT_TRUE(file.good());
  EXPECT_EQ(file.tellg(), std::streampos(5));
  EXPECT_EQ(page.GetNextPageOffset(), next_page);
  ASSERT_FALSE(page.is_full_filled_by_object());
  EXPECT_EQ(page.SearchInfoByKey(stale), 0ULL);
}


TEST(IndexPageFileTest, RestoresRecordsAndLinkIntoAnExistingPage) {
  auto file = OpenTemporaryIndexFile();
  IndexPage source(PAGE_SIZE, 3);
  char first[] = "first";
  char second[] = "second";
  source.AddElem(first, 11);
  source.AddElem(second, 22);
  source.SetNextPageOffset(3 * PAGE_SIZE);
  source.WritePage(file);
  ASSERT_TRUE(file.good());

  IndexPage loaded(PAGE_SIZE, 3);
  char stale[] = "stale";
  loaded.AddElem(stale, 33);
  file.seekg(9);
  loaded.ReadPage(file);

  ASSERT_TRUE(file.good());
  EXPECT_EQ(file.tellg(), std::streampos(9));
  EXPECT_EQ(loaded.GetNextPageOffset(), 3 * PAGE_SIZE);
  EXPECT_EQ(loaded.SearchInfoByKey(first), 11ULL);
  EXPECT_EQ(loaded.SearchInfoByKey(second), 22ULL);
  EXPECT_EQ(loaded.SearchInfoByKey(stale), 0ULL);
}

