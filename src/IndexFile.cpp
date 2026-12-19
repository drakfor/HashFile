#include "IndexFile.hpp"
#include "IndexPage.hpp"
#include "Constants.hpp"
#include <filesystem>
#include <cstdint>


namespace fs = std::filesystem;


IndexFile::IndexFile(
	const char* filename,
	int32_t K,
	int32_t M
) {
	file_.open(filename, std::ios::in | std::ios::out | std::ios::binary);

	// если файл не существует создать его
	if (!file_.is_open()) {

		if (fs::exists(filename)) {
			throw std::runtime_error("Cannot open the file");
		}

		if (K <= 0 || M <= 0) {
			throw std::invalid_argument("Wrong parametrs to create it");
		}

		file_.clear();
    	file_.open(filename, std::ios::out | std::ios::binary);
    	file_.close();

		file_.open(filename, std::ios::in | std::ios::out | std::ios::binary);

		K_ = K, M_ = M;

		CreateEmptyFile();
	}
	// если существует
	else {
		// ошибка если параметры переданные не совпадают
		// с параметрами в файле
		LoadServiceInfo();

		if ((K != -1 && K != K_) ||
			(M != -1 && M != M_) ) {
				throw std::runtime_error("Wrong parameters");
		}
	}

	chains_ = new PageChain*[K_];

	try {
		// создаем цепочки
		for (int i = 0; i < K_; ++i) {
			chains_[i] = new PageChain(file_, GetSegmentOffset(i), M_);
		}
	}
	catch (...) {
		for (int i = 0; i < K_; ++i) {
      delete chains_[i];
    }

    delete[] chains_;
    throw;
	}
}


IndexFile::~IndexFile() {
	for (int i = 0; i < K_; ++i) {
		delete chains_[i];
	}

	delete[] chains_;
}


void IndexFile::CreateEmptyFile() {
	WriteServiceInfo();

	for (int i = 0; i < K_; ++i) {
		IndexPage page(GetSegmentOffset(i), M_);
		page.WritePage(file_);
	}
}


void IndexFile::LoadServiceInfo() {
	file_.seekg(0, std::ios::beg);

	if (!file_.read(reinterpret_cast<char*>(&K_), sizeof(K_)) ||
	    !file_.read(reinterpret_cast<char*>(&M_), sizeof(M_))) {
		throw std::runtime_error("Failed to read service info: incomplete header");
	}

	if (K_ <= 0 || M_ <= 0) {
		throw std::runtime_error("Invalid service info values in header");
	}
}



void IndexFile::WriteServiceInfo() {
	file_.seekp(0, std::ios::beg);

	file_.write(
		reinterpret_cast<const char*>(&K_), 
		sizeof(K_)
	);

	file_.write(
		reinterpret_cast<const char*>(&M_), 
		sizeof(M_)
	);
}


int64_t IndexFile::GetSegmentOffset(int32_t segment) const {
    return 2 * static_cast<int64_t>(sizeof(int32_t)) +
           constants::PAGE_SIZE * segment;
}


uint64_t IndexFile::Hash(const char* key) {

	if (!key) {
		throw std::invalid_argument("Wrong key!");
	}

	// алгоритм хеширования FNV-1a (64-bit)

  constexpr uint64_t OFFSET = 14695981039346656037ULL;
  constexpr uint64_t PRIME = 1099511628211ULL;

  uint64_t hash = OFFSET;

  while (*key != '\0') {
    hash ^= static_cast<unsigned char>(*key);
    hash *= PRIME;
    ++key;
  }

  return hash;
}


PageChain* IndexFile::GetChain(const char* key) const {
	int32_t segment = Hash(key) % K_;

	return chains_[segment];
}


void IndexFile::Insert(const char* key, uint64_t data_insert_pos) {
	GetChain(key)->AddElemToChain(key, data_insert_pos);
}


uint64_t IndexFile::Search(const char* key) const {
	return GetChain(key)->SearchInChain(key);
}


bool IndexFile::Delete(const char* key) {
	return GetChain(key)->DeleteByKey(key);
}


bool IndexFile::Contains(const char* key) const {
	return Search(key) != constants::INVALID_OFFSET;
}


uint64_t IndexFile::GetFileSize() const {
	auto current_pos = file_.tellg();
  file_.seekg(0, std::ios::end);
  auto end_pos = file_.tellg();
  file_.seekg(current_pos); 
  return static_cast<uint64_t>(end_pos);
}


IndexFile::IndexFileStats IndexFile::GetStats() const {
	IndexFileStats stats;

	stats.file_size = GetFileSize();
	stats.K = K_;
	stats.M = M_;

	for (int i = 0; i < K_; ++i) {
		auto chain_stats = chains_[i]->GetStats();

		stats.pages_count += chain_stats.pages_count;
    stats.records_count += chain_stats.records_count;
    stats.used_bytes += chain_stats.used_bytes;

		if (chain_stats.records_count == 0) {
      ++stats.empty_segments;
    }

    stats.max_chain_length = std::max(
      stats.max_chain_length,
      chain_stats.pages_count
    );
	}

	return stats;
}