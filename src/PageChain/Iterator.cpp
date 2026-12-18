#include "PageChain.hpp"


PageChain::Iterator::Iterator(
  PageChain* chain,
  int64_t start_offset
)
  : chain_(chain),
    current_offset_(start_offset)
{
    page_ = chain_->LoadPage(current_offset_);
}


PageChain::Iterator::~Iterator() {
  Flush();
  delete page_;
}


PageChain::Iterator::Iterator(const Iterator& other)
  : chain_(other.chain_),
    current_offset_(other.current_offset_)
{
  if (other.page_) {
    other.Flush();
    page_ = chain_->LoadPage(current_offset_);
  }
}


PageChain::Iterator& PageChain::Iterator::operator=(
  const Iterator& other
) {
  if (this == &other) {
    return *this;
  }

  Flush();
  other.Flush();

  IndexPage* new_page = other.page_
    ? other.chain_->LoadPage(other.current_offset_)
    : nullptr;

  delete page_;
  chain_ = other.chain_;
  current_offset_ = other.current_offset_;
  page_ = new_page;
  return *this;
}


PageChain::Iterator::Iterator(Iterator&& other) noexcept 
  : chain_(other.chain_),
    page_(other.page_),
    current_offset_(other.current_offset_)
{
  other.page_ = nullptr;
  other.chain_ = nullptr;
  other.current_offset_ = -1;
}


PageChain::Iterator& 
PageChain::Iterator::operator=(Iterator&& other) noexcept {
  if (this != &other) {
    if (page_) {
      Flush();
      delete page_;
    }

    chain_ = other.chain_;
    current_offset_ = other.current_offset_;
    page_ = other.page_;

    other.chain_ = nullptr;
    other.current_offset_ = -1;
    other.page_ = nullptr;
  }

  return *this;
}


PageChain::Iterator& PageChain::Iterator::operator++() {
  Flush();

  int64_t next_offset = page_->GetNextPageOffset();

  IndexPage* next_page = chain_->LoadPage(next_offset);

  delete page_;

  current_offset_ = next_offset;
  page_ = next_page;

  return *this;
}


PageChain::Iterator PageChain::Iterator::operator++(int) {
  Iterator temp(*this);

  ++(*this);

  return temp;
}


PageChain::Iterator::reference PageChain::Iterator::operator*() const {
  return *page_;
}


PageChain::Iterator::pointer PageChain::Iterator::operator->() const {
  return page_;
}


bool PageChain::Iterator::operator==(
  const Iterator& other
) const {
  return chain_ == other.chain_
    && current_offset_ == other.current_offset_;
}


bool PageChain::Iterator::operator!=(
  const Iterator& other
) const {
  return !(*this == other);
}


void PageChain::Iterator::Flush() const {
  if (page_) {
    page_->WritePage(chain_->file_);
  }
}


PageChain::Iterator PageChain::begin() {
  return Iterator(this, head_offset_);
}


PageChain::Iterator PageChain::end() {
  return Iterator(this, -1);
}


PageChain::Iterator PageChain::last_page() {
  Iterator it = begin();
  if (it == end()) {
    return it;
  }

  for (; it != end() && (*it).GetNextPageOffset() != -1; ++it);

  return it;
}