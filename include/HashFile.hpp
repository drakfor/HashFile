#pragma once


#include "IndexFile.hpp"
#include "DataFile.hpp"
#include <variant>
#include <optional>
#include <string>


class HashFile {
public:

  /**
   * @param[in] index_filename имя индексного файла
   * @param[in] data_filename имя файла данных
   * @param[in] K количество сегментов хеш таблицы
   * @param[in] M максимальное количество записей на странице
   */
  HashFile(
    const char* index_filename,
    const char* data_filename,
    int K = -1,
    int M = -1
  ) : index_file_(index_filename, K, M),
      data_file_(data_filename) {}

  
  HashFile(
    const std::string& index_filename,
    const std::string& data_filename,
    int K = -1,
    int M = -1
  ) : HashFile(
      index_filename.c_str(),
      data_filename.c_str(),
      K,
      M
    ) {}

  
  using Value = DataFile::Value;

  /**
   * @brief Метод проверки
   * @param[in] key ключ записи
   * @return true если запись найдена иначе false
   */
  bool Contains(const char* key) const;
  bool Contains(const std::string& key) const;


  /**
   * @brief Метод поиска
   * @param[in] key ключ записи
   * @return тип Value если запись найдена
   *         иначе std::nullopt
   */
  std::optional<Value> Search(const char* key) const;
  std::optional<Value> Search(const std::string& key) const;


  /**
   * @brief Метод вставки
   * @param[in] key ключ записи
   * @param[in] value значение записи
   */
  void Insert(const char* key, const Value& value);
  void Insert(const std::string& key, const Value& value);


  /**
   * @brief Метод удаления
   * @param[in] key ключ записи
   * @return true если объект удален 
   */
  bool Delete(const char* key);
  bool Delete(const std::string& key);


  struct HashfileStats {
    IndexFile::IndexFileStats index;
    DataFile::DataFileStats data;
  };


  HashfileStats GetStats() const;


  // явный запрет на копирование и перемещение
  HashFile(const HashFile&) = delete;
  HashFile& operator=(const HashFile&) = delete;


  HashFile(HashFile&&) = delete;
  HashFile& operator=(HashFile&&) = delete;

private:
  IndexFile index_file_;
  DataFile data_file_;

  static void ValidateKey(const char* key);
  static void ValidateKey(const std::string& key);
};