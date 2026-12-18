#pragma once

#include <fstream>
#include <cstdint>
#include "Exceptions.hpp"


// размер страницы с учетом служебной информации



/**
 * @brief Класс страницы индекс-файла
 * @details Переполнение страницы по памяти или количеству записей
 * 					контролируется вышестоящим классом
 */
class IndexPage {
public:

  /**
   * @brief Конструктор
   * @param[in] position_in_file Расположение страницы в файле индексов
   * @param[in] M Максимальное количество записей на странице
   * @details Инициализируется массив ключей размера M
   *          Остальные внутренние параметры считываются при чтении файла
   *          По сути инициализирует пустую страницу
   */
  IndexPage(int64_t position_in_file, int32_t M);


  /**
   * @brief Деструктор
   */
  ~IndexPage() { delete[] keys_; }


	/** 
	* @brief Метод записи страницы в файл
	* @details Для определения места записи используется 
					 	 внутренний параметр position_in_file_
	* @post Указатель записи остается неизменным
	*/
	void WritePage(std::fstream& file) const;


	/** 
	* @brief Метод чтения информации из файла в объект страницы
	* @details Место начала чтения определяется на основе параметра position_in_file_
					   Чтение производится в уже существующий объект, предыдущие данные 
					   удаляются
	* @post Указатель чтения остается неизменным
	*/
	void ReadPage(std::fstream& file);


  /**
   * @brief Метод добавления элемента на страницу
   * @param[in] key Ключ записи, копируется внутри метода для записи
   * @param[in] data_insert_pos Позиция записи в главном файле
   * @throw page_overflowing Если произошло переполнение страницы по памяти 
   *        или количеству элементов
   */
	void AddElem(const char* key, uint64_t data_insert_pos);


  /**
   * @brief Метод поиска местонахождения записи в главном файле по ключу
   * @param[in] key Ключ записи
   * @return 0 если запись не была найдена
   */
  uint64_t SearchInfoByKey(const char* key) const;


  /**
   * @brief Метод удаления записи по ключу
   * @param[in] key Ключ записи
   * @details удаляет первый попавшийся элемент
   * @return true если удаление произвелось иначе false
   */
  bool DeleteByKey(const char* key);


  /**
   * @brief получить смещение на следующую страницу в цепи
   */
  long long GetNextPageOffset() const;


  /**
   * @brief сеттер для смещения на следующую страницу в цепи
   */
  void SetNextPageOffset(int64_t offset);


  /**
   * @brief заполнен ли лимит на объекты на странице
   */
  bool is_full_filled_by_object() const;

  
  /**
   * @brief заполнен ли лимит по памяти на странице
   * @param[in] key Ключ записи
   * @param[in] data_insert_pos Позиция записи в главном файле
   * @details также добавляет служебную переменную int как размер строки
   */
  bool is_full_filled_by_memory(const char* key, uint64_t pos) const;


  uint32_t GetObjectCount() const;
  uint32_t GetBytesCount() const;


  IndexPage(const IndexPage&) = delete;
  IndexPage& operator=(const IndexPage&) = delete;

  IndexPage(IndexPage&&) noexcept = delete;
  IndexPage& operator=(IndexPage&&) noexcept = delete;


private:

	struct StringKey; // предварительное объявление структуры

	/*
	Содержимое файла
	next_page_offset - смещение от начала файла до следующей страницы в цепочке
	keys_ - пары ключ - место в главном файле
	*/
	int64_t next_page_offset_ = -1;
	StringKey* keys_ = nullptr;

	/*
	Служебная информация (не идет в запись файла)
	M_ - максимальное количество записей на странице
	current_objects_count_ - счетчик текущих объектов
	current_bytes_count_ - текущее количество занятых байтов на странице
	position_in_file_ - позиция в файле от его начала в байтах
  is_dirty - производились ли на страницы изменения 
	*/
	int32_t M_;
	uint32_t current_objects_count_ = 0;
	uint32_t current_bytes_count_ = sizeof(uint64_t);
	int64_t position_in_file_;
  mutable bool is_dirty = false; // mutable для изменения сосояния страницы внутри итератора


	/*
	Структура ключ - запись в главном файле
	Реализован оператор перемещения
	ReadFromFile(std::fstream&) - чтение в объект из файла со сдвигом указателя
	WriteToFile(std::fstream&) - запись в файл из объекта со сдвигом указателя
	*/
	struct StringKey {
    uint32_t size_ = 0;
    char* k_ = nullptr;
    uint64_t p_ = 0;

    StringKey(const char* k, uint64_t p);
    StringKey() = default;

    ~StringKey() { delete[] k_; }

    StringKey(StringKey&& other) noexcept 
      : size_(other.size_), k_(other.k_), p_(other.p_) {
      other.size_ = 0;
      other.k_ = nullptr;
      other.p_ = 0;
    }

    StringKey& operator=(StringKey&& other) noexcept {
      if (this != &other) {
        delete[] k_; 

        size_ = other.size_;
        k_ = other.k_;
        p_ = other.p_;

        other.size_ = 0;
        other.k_ = nullptr;
        other.p_ = 0;
      }
      return *this;
    }

    StringKey(const StringKey&) = delete;
    StringKey& operator=(const StringKey&) = delete;

    bool is_empty_obj() const;

    void ReadFromFile(std::fstream& file);
    void WriteToFile(std::fstream& file) const;

    /**
     * @brief Размер объекта в байтах
     */
    int32_t get_obj_size() const;
  };



};