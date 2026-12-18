#include "PageChain.hpp"


PageChain::ConstIterator::ConstIterator(
    const PageChain* chain,
    int64_t start_offset
)
    : chain_(chain),
      current_offset_(start_offset)
{
    if (chain_) {
        page_ = chain_->LoadPage(current_offset_);
    }
}


PageChain::ConstIterator::ConstIterator(
    const ConstIterator& other
)
    : chain_(other.chain_),
      current_offset_(other.current_offset_)
{
    if (other.page_) {
        page_ = chain_->LoadPage(current_offset_);
    }
}


PageChain::ConstIterator& PageChain::ConstIterator::operator=(
    const ConstIterator& other
) {
    if (this == &other) {
        return *this;
    }

    const IndexPage* new_page = other.page_
        ? other.chain_->LoadPage(other.current_offset_)
        : nullptr;

    delete page_;

    chain_ = other.chain_;
    current_offset_ = other.current_offset_;
    page_ = new_page;

    return *this;
}


PageChain::ConstIterator::ConstIterator(ConstIterator&& other) noexcept
  : chain_(other.chain_),
    current_offset_(other.current_offset_),
    page_(other.page_)
{
  other.chain_ = nullptr;
  other.current_offset_ = -1;
  other.page_ = nullptr;
}


PageChain::ConstIterator& PageChain::ConstIterator::operator=(
  ConstIterator&& other
) noexcept 
{
  if (this != &other) {
    delete page_;

    chain_ = other.chain_;
    current_offset_ = other.current_offset_;
    page_ = other.page_;

    other.chain_ = nullptr;
    other.current_offset_ = -1;
    other.page_ = nullptr;
  }

  return *this;
}


PageChain::ConstIterator::~ConstIterator() {
    delete page_;
}


PageChain::ConstIterator& PageChain::ConstIterator::operator++() {
    int64_t next_offset = page_->GetNextPageOffset();

    const IndexPage* next_page = chain_->LoadPage(next_offset);

    delete page_;

    current_offset_ = next_offset;
    page_ = next_page;

    return *this;
}


PageChain::ConstIterator PageChain::ConstIterator::operator++(int) {
    ConstIterator temp(*this);

    ++(*this);

    return temp;
}


PageChain::ConstIterator::reference
PageChain::ConstIterator::operator*() const {
    return *page_;
}


PageChain::ConstIterator::pointer
PageChain::ConstIterator::operator->() const {
    return page_;
}


bool PageChain::ConstIterator::operator==(
    const ConstIterator& other
) const {
    return chain_ == other.chain_
        && current_offset_ == other.current_offset_;
}


bool PageChain::ConstIterator::operator!=(
    const ConstIterator& other
) const {
    return !(*this == other);
}


PageChain::ConstIterator PageChain::begin() const {
    return ConstIterator(this, head_offset_);
}


PageChain::ConstIterator PageChain::end() const {
    return ConstIterator(this, -1);
}


PageChain::ConstIterator PageChain::cbegin() const {
    return begin();
}


PageChain::ConstIterator PageChain::cend() const {
    return end();
}


