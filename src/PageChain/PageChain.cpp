#include "PageChain.hpp"


PageChain::PageChain(
  std::fstream& file,
  int64_t head_offset,
  int32_t M
) : file_(file), head_offset_(head_offset), M_(M) {}


IndexPage* PageChain::LoadPage(int64_t offset) const {
  if (offset == -1) {
    return nullptr;
  }

  IndexPage* page = new IndexPage(offset, M_);

  try {
    page->ReadPage(file_);
  } catch (...) {
    delete page;
    throw;
  }

  return page;
}


PageChain::Iterator PageChain::AddNewPage() {
  long long prev_pos = file_.tellp();

  file_.seekp(0, std::ios::end);
  long long new_page_pos = file_.tellp();

  IndexPage new_page(new_page_pos, M_);
  new_page.WritePage(file_);

  if (head_offset_ == -1) {
    head_offset_ = new_page_pos;
  } else {

    for (auto it = begin(); it != end(); ++it) {
      if (it->GetNextPageOffset() == -1) {
        it->SetNextPageOffset(new_page_pos);
        it.Flush();
        break;
      }
      
    }
  }

  file_.seekp(prev_pos);

  return Iterator(this, new_page_pos);
}


void PageChain::AddElemToChain(
  const char* key, 
  uint64_t data_insert_pos
) {
  for (auto& page : *this) {
    // если не хватает места по объектам переход на след.
    if (page.is_full_filled_by_object()) {
      continue;
    }

    // если не хватает места по памяти переход на след.
    if (page.is_full_filled_by_memory(key, data_insert_pos)) {
      continue;
    }

    page.AddElem(key, data_insert_pos);
    return;
  }

  // если элемент не добавлен то места нет
  // создать новую страницу
  auto page = AddNewPage();
  page->AddElem(key, data_insert_pos);
}


uint64_t PageChain::SearchInChain(const char* key) const {
  uint64_t found;
  
  for (const auto& page : *this) {
    found = page.SearchInfoByKey(key);

    if (found != 0) {
      return found;
    }
  }

  return 0;
}


bool PageChain::DeleteByKey(const char* key) {
  for (auto& page : *this) {
    if (page.DeleteByKey(key)) {
      return true;
    }
  }
  return false;
}


PageChain::PageChainStats 
PageChain::GetStats() const {
  PageChainStats stats;

  for (const auto& page: *this) {
    ++stats.pages_count;
    stats.records_count += page.GetObjectCount();
    stats.used_bytes += page.GetBytesCount();
  }

  return stats;
}