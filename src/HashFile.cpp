#include "HashFile.hpp"
#include "Constants.hpp"
#include <iostream>


void HashFile::ValidateKey(const char* key) {
	if (!key || *key == '\0') {
    throw std::invalid_argument("Key cannot be null or empty");
  }
}


void HashFile::ValidateKey(const std::string& key) {
  if (key.empty() || key.find('\0') != std::string::npos) {
    throw std::invalid_argument("Invalid key");
  }
}


bool HashFile::Contains(const char* key) const {
	ValidateKey(key);

  return index_file_.Search(key) 
		!= constants::INVALID_OFFSET;
}


bool HashFile::Contains(const std::string& key) const {
  ValidateKey(key);
  return Contains(key.c_str());
}


std::optional<HashFile::Value> 
HashFile::Search(const char* key) const {
	ValidateKey(key);

	uint64_t offset = index_file_.Search(key);

	if (offset == constants::INVALID_OFFSET) {
		return std::nullopt;
	}

	return data_file_.Read(offset);
}


std::optional<HashFile::Value> 
HashFile::Search(const std::string& key) const {
  ValidateKey(key);
  return Search(key.c_str());
}


void HashFile::Insert(const char* key, const Value& value) {
  ValidateKey(key);

  if (index_file_.Contains(key)) {
    throw std::invalid_argument("Key already exists");
  }

  uint64_t offset = data_file_.Write(value);

  try {
    index_file_.Insert(key, offset);
  }
  catch (...) {
    data_file_.Delete(offset);
    throw;
  }
}


void HashFile::Insert(
  const std::string& key, 
  const HashFile::Value& value) {
    ValidateKey(key);
    return Insert(key.c_str(), value);
}


bool HashFile::Delete(const char* key) {
  ValidateKey(key);

  uint64_t offset = index_file_.Search(key);

  if (offset == constants::INVALID_OFFSET) {
    return false;
  }

  return index_file_.Delete(key)
    && data_file_.Delete(offset);
}


bool HashFile::Delete(const std::string& key) {
  ValidateKey(key);
  return Delete(key.c_str());
}


HashFile::HashfileStats HashFile::GetStats() const {
  HashfileStats stats;

  stats.index = index_file_.GetStats();
  stats.data = data_file_.GetStats();

  return stats;
}