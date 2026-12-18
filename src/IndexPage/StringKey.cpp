#include "IndexPage.hpp"
#include <cstring>


IndexPage::StringKey::StringKey(const char* k, uint64_t p) {
  p_ = p;
  size_ = std::strlen(k);
  k_ = new char[size_ + 1];
  std::strcpy(k_, k);
}


void IndexPage::StringKey::ReadFromFile(std::fstream& index_file) {
  uint32_t new_size;
  index_file.read(
    reinterpret_cast<char*>(&new_size), 
    sizeof(new_size)
  );

  if (new_size == 0) {
    return;
  }

  delete[] k_;

  k_ = new char[new_size + 1];

  index_file.read(k_, new_size);
  k_[new_size] = '\0';

  index_file.read(
    reinterpret_cast<char*>(&p_), 
    sizeof(p_)
  );

  size_ = new_size;
}


void IndexPage::StringKey::WriteToFile(std::fstream& index_file) const {
  index_file.write(
    reinterpret_cast<const char*>(&size_), 
    sizeof(size_)
  );

  index_file.write(k_, size_);

  index_file.write(
    reinterpret_cast<const char*>(&p_), 
    sizeof(p_)
  );
}


int32_t IndexPage::StringKey::get_obj_size() const {
  return sizeof(size_) + size_ + sizeof(p_);
}


bool IndexPage::StringKey::is_empty_obj() const {
  return k_ == nullptr;
}