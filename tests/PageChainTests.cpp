#include "IndexPage.hpp"
#include "PageChain.hpp"

#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <unistd.h>

static PageChain MakeChain(std::fstream& file, int capacity, long long head = -1) {
  return PageChain(file, head, capacity);
}

static std::fstream OpenIndexFile() {
  char path[] = "/tmp/PageChainTest-XXXXXX";
  const int fd = mkstemp(path);
  if (fd == -1) {
    throw std::runtime_error("Cannot create temporary index file");
  }

  std::fstream file(path, std::ios::in | std::ios::out | std::ios::binary);
  close(fd);
  EXPECT_EQ(std::remove(path), 0);
  if (!file.is_open()) {
    throw std::runtime_error("Cannot open temporary index file");
  }
  return file;
}

TEST(PageChainTest, EmptyChainHasNoPagesOrRecords) {
  auto file = OpenIndexFile();
  auto chain = MakeChain(file, 2);
  const PageChain& view = chain;
  char key[] = "missing";

  EXPECT_EQ(chain.begin(), chain.end());
  EXPECT_EQ(chain.last_page(), chain.end());
  EXPECT_EQ(view.begin(), view.end());
  EXPECT_EQ(view.cbegin(), view.cend());
  EXPECT_EQ(view.SearchInChain(key), 0ULL);
  EXPECT_FALSE(chain.DeleteByKey(key));
}

TEST(PageChainTest, KeepsRecordsOnOnePageUntilItIsFull) {
  auto file = OpenIndexFile();
  auto chain = MakeChain(file, 2);
  char first[] = "first";
  char second[] = "second";
  const auto offset = (1ULL << 32) + 17;

  chain.AddElemToChain(first, offset);
  chain.AddElemToChain(second, 22);

  auto page = chain.begin();
  ASSERT_NE(page, chain.end());
  EXPECT_EQ(page, chain.last_page());
  EXPECT_EQ(page->SearchInfoByKey(first), offset);
  EXPECT_EQ(page->SearchInfoByKey(second), 22ULL);
  EXPECT_EQ(chain.SearchInChain(first), offset);
  EXPECT_EQ(++page, chain.end());
}

TEST(PageChainTest, ReusesSpaceOnTheFirstPageAfterDeletion) {
  auto file = OpenIndexFile();
  auto chain = MakeChain(file, 1);
  char first[] = "first";
  char second[] = "second";
  char replacement[] = "replacement";
  chain.AddElemToChain(first, 11);
  chain.AddElemToChain(second, 22);

  ASSERT_TRUE(chain.DeleteByKey(first));
  EXPECT_EQ(chain.SearchInChain(first), 0ULL);
  chain.AddElemToChain(replacement, 33);

  auto page = chain.cbegin();
  ASSERT_NE(page, chain.cend());
  EXPECT_EQ(page->SearchInfoByKey(replacement), 33ULL);
  ASSERT_NE(++page, chain.cend());
  EXPECT_EQ(page->SearchInfoByKey(second), 22ULL);
  EXPECT_EQ(++page, chain.cend());
}

TEST(PageChainTest, SearchesAndDeletesMatchingKeysInChainOrder) {
  auto file = OpenIndexFile();
  auto chain = MakeChain(file, 1);
  char duplicate[] = "duplicate";
  char middle[] = "middle";
  chain.AddElemToChain(duplicate, 11);
  chain.AddElemToChain(middle, 22);
  chain.AddElemToChain(duplicate, 33);

  EXPECT_EQ(chain.SearchInChain(duplicate), 11ULL);
  ASSERT_TRUE(chain.DeleteByKey(duplicate));
  EXPECT_EQ(chain.SearchInChain(duplicate), 33ULL);
  ASSERT_TRUE(chain.DeleteByKey(duplicate));
  EXPECT_EQ(chain.SearchInChain(duplicate), 0ULL);
  EXPECT_FALSE(chain.DeleteByKey(duplicate));
  EXPECT_EQ(chain.SearchInChain(middle), 22ULL);
}


TEST(PageChainTest, ReportsAReadFailureAndCanReadAgainAfterRecovery) {
  auto file = OpenIndexFile();
  auto chain = MakeChain(file, 1);
  char key[] = "key";
  chain.AddElemToChain(key, 11);

  file.setstate(std::ios::failbit);
  EXPECT_THROW(chain.begin(), std::runtime_error);
  EXPECT_THROW(chain.SearchInChain(key), std::runtime_error);
  file.clear();
  EXPECT_EQ(chain.SearchInChain(key), 11ULL);
}

template <typename Chain>
static void CheckTraversal(Chain& chain, char* first, char* last) {
  auto it = chain.begin();
  ASSERT_NE(it, chain.end());
  auto copy = it;
  EXPECT_EQ(copy, it);

  auto previous = it++;
  ASSERT_NE(it, chain.end());
  ASSERT_EQ(previous, copy);
  ASSERT_NE(previous, chain.end());
  EXPECT_EQ((*previous).SearchInfoByKey(first), 11ULL);
  EXPECT_EQ(it->SearchInfoByKey(last), 22ULL);
  EXPECT_NE(copy, it);

  auto assigned = chain.end();
  assigned = it;
  ASSERT_EQ(assigned, it);
  EXPECT_EQ(assigned->SearchInfoByKey(last), 22ULL);
  EXPECT_EQ(&++copy, &copy);
  EXPECT_EQ(copy, it);
  EXPECT_EQ(++it, chain.end());
  EXPECT_NE(assigned, it);
  EXPECT_EQ(++assigned, chain.end());
}

template <typename Chain>
static void CheckIteratorAssignment(Chain& chain, char* key) {
  decltype(chain.begin()) it;
  it = chain.begin();
  ASSERT_NE(it, chain.end());

  const auto& same = it;
  EXPECT_EQ(&(it = same), &it);
  ASSERT_NE(it, chain.end());
  EXPECT_EQ(it->SearchInfoByKey(key), 11ULL);

  it = chain.end();
  auto copy = it;
  EXPECT_EQ(copy, chain.end());
}

TEST(PageChainIteratorTest, BothIteratorsSupportSelfAssignmentAndEndCopies) {
  auto file = OpenIndexFile();
  auto chain = MakeChain(file, 1);
  char key[] = "key";
  chain.AddElemToChain(key, 11);

  CheckIteratorAssignment(chain, key);
  const PageChain& view = chain;
  CheckIteratorAssignment(view, key);
}

TEST(PageChainIteratorTest, MutableAndConstIteratorsFollowStoredPageLinks) {
  auto file = OpenIndexFile();
  // Хвост записан первым. К началу цепочки ведёт ненулевое смещение.
  IndexPage tail(0, 1);
  char last[] = "last";
  tail.AddElem(last, 22);
  tail.WritePage(file);
  file.seekp(0, std::ios::end);
  const long long head_offset = file.tellp();
  IndexPage head(head_offset, 1);
  char first[] = "first";
  head.AddElem(first, 11);
  head.SetNextPageOffset(0);
  head.WritePage(file);

  auto chain = MakeChain(file, 1, head_offset);
  const PageChain& view = chain;
  static_assert(std::is_same_v<decltype(*chain.begin()), IndexPage&>);
  static_assert(std::is_same_v<decltype(*view.begin()), const IndexPage&>);
  static_assert(std::is_same_v<decltype(*chain.cbegin()), const IndexPage&>);
  EXPECT_EQ(view.begin(), chain.cbegin());
  EXPECT_EQ(view.end(), chain.cend());
  {
    SCOPED_TRACE("Iterator");
    CheckTraversal(chain, first, last);
  }
  {
    SCOPED_TRACE("ConstIterator");
    CheckTraversal(view, first, last);
  }
}

TEST(PageChainIteratorTest, FlushMakesEditsVisibleWhileTheIteratorIsAlive) {
  auto file = OpenIndexFile();
  auto chain = MakeChain(file, 2);
  char original[] = "original";
  char added[] = "added";
  chain.AddElemToChain(original, 11);

  auto it = chain.begin();
  ASSERT_NE(it, chain.end());
  it->AddElem(added, 22);
  it.Flush();
  EXPECT_EQ(chain.SearchInChain(added), 22ULL);
}

TEST(PageChainIteratorTest, IncrementAndDestructionSaveChangesToEachPage) {
  auto file = OpenIndexFile();
  auto chain = MakeChain(file, 1);
  char first[] = "first";
  char second[] = "second";
  chain.AddElemToChain(first, 11);
  chain.AddElemToChain(second, 22);

  {
    auto it = chain.begin();
    ASSERT_NE(it, chain.end());
    ASSERT_TRUE((*it).DeleteByKey(first));
    ASSERT_NE(++it, chain.end());
    EXPECT_EQ(chain.SearchInChain(first), 0ULL);
    ASSERT_TRUE(it->DeleteByKey(second));
  }
  EXPECT_EQ(chain.SearchInChain(second), 0ULL);
}

TEST(PageChainIteratorTest, CopiesReadTheCurrentValueOfAnEditedPage) {
  auto file = OpenIndexFile();
  auto chain = MakeChain(file, 2);
  char key[] = "key";
  char added[] = "added";
  chain.AddElemToChain(key, 11);

  auto it = chain.begin();
  ASSERT_NE(it, chain.end());
  it->AddElem(added, 22);
  auto copy = it;
  auto assigned = chain.end();
  assigned = it;

  ASSERT_EQ(copy, it);
  ASSERT_EQ(assigned, it);
  EXPECT_EQ(copy->SearchInfoByKey(added), 22ULL);
  EXPECT_EQ(assigned->SearchInfoByKey(added), 22ULL);
}

TEST(PageChainIteratorTest, PostIncrementReturnsThePageAsItWasBeforeAdvancing) {
  auto file = OpenIndexFile();
  auto chain = MakeChain(file, 1);
  char key[] = "key";
  chain.AddElemToChain(key, 11);

  auto it = chain.begin();
  ASSERT_NE(it, chain.end());
  ASSERT_TRUE(it->DeleteByKey(key));
  auto previous = it++;

  ASSERT_NE(previous, chain.end());
  EXPECT_EQ(previous->SearchInfoByKey(key), 0ULL);
  EXPECT_EQ(it, chain.end());
  EXPECT_EQ(chain.SearchInChain(key), 0ULL);
}

TEST(PageChainIteratorTest, AssigningEndPreservesEditsToThePageBeingLeft) {
  auto file = OpenIndexFile();
  auto chain = MakeChain(file, 1);
  char key[] = "key";
  chain.AddElemToChain(key, 11);

  {
    auto it = chain.begin();
    ASSERT_NE(it, chain.end());
    ASSERT_TRUE(it->DeleteByKey(key));
    it = chain.end();
  }
  EXPECT_EQ(chain.SearchInChain(key), 0ULL);
}
