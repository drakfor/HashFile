#pragma once


#include "PageChain.hpp"
#include <cstdint>


class IndexFile {
public:

	IndexFile(
		const char* filename,
		int32_t K = -1,
		int32_t M = -1
	);

	~IndexFile();

	IndexFile(const IndexFile&) = delete;
  	IndexFile& operator=(const IndexFile&) = delete;

	IndexFile(IndexFile&&) noexcept = delete;
	IndexFile& operator=(IndexFile&&) noexcept = delete;

	/**
	 * @brief Вставка пары ключ-значение в файл
	 * @param[in] key ключ записи
	 * @param[in] data_insert_pos позиция записи
	 */
	void Insert(const char* key, uint64_t data_insert_pos);


	/**
	 * @brief Поиск записи в файле по ключу
	 * @param[in] key ключ записи
	 * @return 0 если запись не найдена
	 */
	uint64_t Search(const char* key) const;


	/**
	 * @brief Удаление элемента
	 * @param[in] key ключ записи
	 * @return true если запись удалена иначе false
	 */
	bool Delete(const char* key);


	bool Contains(const char* key) const;


	struct IndexFileStats {
		uint64_t file_size = 0;
		uint64_t pages_count = 0;
		uint64_t records_count = 0;
		uint64_t used_bytes = 0;
		uint64_t empty_segments = 0;
		uint64_t max_chain_length = 0;

		int32_t K = 0;
		int32_t M = 0;
	};


	IndexFileStats GetStats() const;
	

private:
  mutable std::fstream file_;

	int32_t K_ = 0; // количество сегментов хеш таблицы
	int32_t M_ = 0; 

	PageChain** chains_ = nullptr;

  void LoadServiceInfo();
  void WriteServiceInfo();
	void CreateEmptyFile();

	int64_t GetSegmentOffset(int32_t segment) const;

	static uint64_t Hash(const char* key);

	// взять нужную по хешу цепочку
	PageChain* GetChain(const char* key) const;

	uint64_t GetFileSize() const;
};


