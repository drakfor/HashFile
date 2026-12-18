#include "DataFile.hpp"


void DataFile::FreeBlockManager::MergeBlocks() {
  std::size_t i = 0;

  while (i + 1 < count_) {
    if (blocks_[i].offset_ + blocks_[i].size_ ==
      blocks_[i + 1].offset_) {

      blocks_[i].size_ += blocks_[i + 1].size_;

      RemoveBlock(i + 1);
    }
    else {
      ++i;
    }
  }
}


void DataFile::FreeBlockManager::RemoveBlock(int32_t ind) {
  if (ind < 0 || ind >= count_) {
    return;
  }
  for (int i = ind; i < count_ - 1; ++i) {
    blocks_[i] = blocks_[i + 1];
  }
  count_--;
  blocks_[count_] = {0, 0};
}



bool DataFile::FreeBlockManager::AddBlock(
  std::uint64_t offset,
  std::uint64_t size
) {
  if (size == 0) {
    return false;
  }

  std::size_t ind = 0;

  while (ind < count_ && offset > blocks_[ind].offset_) {
    ++ind;
  }

    // проверка пересечения с левым блоком
  if (ind > 0 &&
    blocks_[ind - 1].offset_ + blocks_[ind - 1].size_ > offset) {
    return false;
  }

  // проверка пересечения с правым блоком
  if (ind < count_ &&
    offset + size > blocks_[ind].offset_) {
    return false;
  }

  // объединение с левым блоком
  if (ind > 0 &&
    blocks_[ind - 1].offset_ + blocks_[ind - 1].size_ == offset) {
        
    blocks_[ind - 1].size_ += size;

    MergeBlocks();
    return true;
  }

    // объединение с правым блоком
  if (ind < count_ &&
    offset + size == blocks_[ind].offset_) {

    blocks_[ind].offset_ = offset;
    blocks_[ind].size_ += size;

    MergeBlocks();
    return true;
  }

  if (is_full()) {
    return false;
  }

  for (std::size_t i = count_; i > ind; --i) {
    blocks_[i] = blocks_[i - 1];
  }

  blocks_[ind].offset_ = offset;
  blocks_[ind].size_ = size;

  ++count_;

  return true;
}


std::optional<uint64_t> DataFile::FreeBlockManager::Allocate(
  uint64_t size
) {
  if (size == 0) {
    return std::nullopt;
  }

  std::size_t best = count_;

  // поиск наименьшего подходящего блока
  for (std::size_t i = 0; i < count_; ++i) {
    if (blocks_[i].size_ == size) {
      best = i;
      break;
    }

    if (blocks_[i].size_ > size &&
        (best == count_ || blocks_[i].size_ < blocks_[best].size_)) {
          best = i;
    }
  }

  // подходящий блок отсутствует
  if (best == count_) {
    return std::nullopt;
  }

  uint64_t offset = blocks_[best].offset_;
  uint64_t remaining = blocks_[best].size_ - size;

  // удаляем блок если остаток слишком маленький
  if (remaining < MIN_BLOCK_SIZE) {
    RemoveBlock(best);
  }
  else {
    blocks_[best].offset_ += size;
    blocks_[best].size_ -= size;
  }

  return offset;
}


bool DataFile::FreeBlockManager::is_full() {
	return CAPACITY == count_;
}


bool DataFile::FreeBlockManager::is_empty() {
	return count_ == 0;
}


void DataFile::FreeBlockManager::Save(std::ostream& file) const {
  static_assert(std::is_trivially_copyable_v<FreeBlock>);
  static_assert(sizeof(FreeBlock) == 16);

  file.write(
    reinterpret_cast<const char*>(&count_),
    sizeof(count_)
  );

  file.write(
    reinterpret_cast<const char*>(blocks_),
    sizeof(blocks_)
  );

  if (!file) {
    throw std::runtime_error("Free blocks write error");
  }
}


void DataFile::FreeBlockManager::Load(std::istream& file) {
  file.read(
    reinterpret_cast<char*>(&count_),
    sizeof(count_)
  );

  if (!file || count_ > CAPACITY) {
    throw std::runtime_error("Invalid free blocks count");
  }

  file.read(
    reinterpret_cast<char*>(blocks_),
    sizeof(blocks_)
  );

  if (!file) {
    throw std::runtime_error("Free blocks read error");
  }
}


uint64_t DataFile::FreeBlockManager::GetFreeBlockcount() const {
  return count_;
}


uint64_t DataFile::FreeBlockManager::GetFreeMemory() const {

  uint32_t memory = 0;

  for (int i = 0; i < count_; ++i) {
    memory += blocks_[i].size_;
  }

  return memory;
}


uint64_t DataFile::FreeBlockManager::GetBiggestBlockSize() const {

  uint64_t memory = 0;

  for (int i = 0; i < count_; ++i) {
    memory = std::max(memory, blocks_[i].size_);
  }

  return memory;
}