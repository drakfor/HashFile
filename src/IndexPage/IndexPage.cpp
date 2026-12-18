#include "IndexPage.hpp"
#include "Constants.hpp"
#include <cstring>
#include <iostream>
#include "PerformanceCounter.hpp"


IndexPage::IndexPage(int64_t position_in_file, int32_t M) {
  position_in_file_ = position_in_file;
  M_ = M;
  keys_ = new StringKey[M_];
  is_dirty = true;
}


void IndexPage::WritePage(std::fstream& file) const {
  if (!is_dirty) {
    return;
  }

  if (!file) {
    throw std::runtime_error("Invalid file state");
  }

  if (current_bytes_count_ < sizeof(next_page_offset_) ||
    current_bytes_count_ > constants::PAGE_SIZE) {
    throw std::runtime_error("Invalid page size");
  }

  std::streampos previous_pos = file.tellp();

  file.seekp(position_in_file_, std::ios::beg);

  file.write(
    reinterpret_cast<const char*>(&next_page_offset_),
    sizeof(next_page_offset_)
  );

  for (int i = 0; i < current_objects_count_; ++i) {
    keys_[i].WriteToFile(file);
  }

  const int zero_bytes = constants::PAGE_SIZE - current_bytes_count_;

  char buffer[constants::PAGE_SIZE]{};

  file.write(buffer, zero_bytes);

  if (!file) {
    throw std::runtime_error("Failed to write page");
  }

  file.seekp(previous_pos);

  is_dirty = false;

  ++performance::pages_written;
}


void IndexPage::ReadPage(std::fstream& file) {
  if (!file) {
    throw std::runtime_error("Failed to read page");
  }
    
  std::streampos previous_pos = file.tellg();

  file.seekg(position_in_file_);

  current_objects_count_ = 0;
  current_bytes_count_ = sizeof(next_page_offset_);

  for (int i = 0; i < M_; ++i) {
    keys_[i] = StringKey{};
  }

  file.read(
    reinterpret_cast<char*>(&next_page_offset_),
    sizeof(next_page_offset_)
  );

  for (int i = 0; i < M_; ++i) {
    std::size_t remaining_bytes =
      constants::PAGE_SIZE - current_bytes_count_;

    if (remaining_bytes < sizeof(keys_[i].size_)) {
      break;
    }

    keys_[i].ReadFromFile(file);

    if (!file) {
      throw std::runtime_error("Failed to read key");
    }

    if (keys_[i].is_empty_obj()) {
      break;
    }

    ++current_objects_count_;
    current_bytes_count_ += keys_[i].get_obj_size();
  }

  file.seekg(previous_pos);

  is_dirty = false;

  ++performance::pages_read;
}


void IndexPage::AddElem(const char* key, uint64_t data_insert_pos) {
  StringKey key_obj(key, data_insert_pos);

  int key_obj_size = key_obj.get_obj_size();
  int current_page_size = key_obj_size + current_bytes_count_;

  if (current_page_size > constants::PAGE_SIZE 
    || current_objects_count_ == M_) {
    throw page_overflow("Page is already full");
  }
  
  keys_[current_objects_count_++] = std::move(key_obj);
  current_bytes_count_ += key_obj_size;
  is_dirty = true;
}


uint64_t IndexPage::SearchInfoByKey(const char* key) const {
  if (keys_ == nullptr) {
    return constants::INVALID_OFFSET;
  }

  for (int i = 0; i < current_objects_count_; ++i) {
    if (std::strcmp(key, keys_[i].k_) == 0) {
      return keys_[i].p_;
    }
  }

  return constants::INVALID_OFFSET;
}


bool IndexPage::DeleteByKey(const char* key) {
  if (keys_ == nullptr) {
    return false;
  }

  for (int i = 0; i < current_objects_count_; ++i) {
    if (std::strcmp(key, keys_[i].k_) == 0) {
      current_bytes_count_ -= keys_[i].get_obj_size();

      if (i == current_objects_count_ - 1) {
        keys_[i] = StringKey{};
      }
      else {
        // keys_[current_objects_count_ - 1] - последний объект 
        keys_[i] = std::move(keys_[current_objects_count_ - 1]);
      }

      current_objects_count_--;
      is_dirty = true;
      return true;
    }
  }

  return false;
}


long long IndexPage::GetNextPageOffset() const {
  return next_page_offset_;
}


void IndexPage::SetNextPageOffset(int64_t offset) {
  next_page_offset_ = offset;
  is_dirty = true;
}


bool IndexPage::is_full_filled_by_object() const {
  return current_objects_count_ >= M_;
}


bool IndexPage::is_full_filled_by_memory(
  const char* key, 
  uint64_t pos
) const {
  int32_t record_memory = strlen(key) + sizeof(pos) + sizeof(int);
  return constants::PAGE_SIZE - current_bytes_count_ < record_memory;
}


uint32_t IndexPage::GetObjectCount() const {
  return current_objects_count_;
}


uint32_t IndexPage::GetBytesCount() const {
  return current_bytes_count_;
}