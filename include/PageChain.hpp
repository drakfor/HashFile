#pragma once


#include "IndexPage.hpp"
#include <iterator>


/**
 * @brief Односвязный список индексных страниц
 * @details перемещение внутри происходит с помощью итератора
 */
class PageChain {
public:


  /**
   * @brief Конструктор
   * @param[in] file индексный файл
   * @param[in] head_offset начало цепочки в файле
   * @param[in] M максимальное количество записей на странице
   */
  PageChain(
    std::fstream& file,
    int64_t head_offset,
    int32_t M
  );

  /**
   * @brief Добавить элемент 
   * @param[in] key Ключ записи
   * @param[in] data_insert_pos Позиция записи в главном файле
   * @details Добавляет элемент на первую свободную страницу
   *          если таких нет, то создает новую
   */
  void AddElemToChain(const char* key, uint64_t data_insert_pos);


  /**
   * @brief Поиск элемента по ключу
   * @param[in] key Ключ записи
   * @return uint64_t позиция записи в основном файле
   * @details возвращает 0 если запись не найдена
   */
  uint64_t SearchInChain(const char* key) const;


  /**
   * @brief Удаление элемента по ключу
   * @param[in] key Ключ записи
   */
  bool DeleteByKey(const char* key);


  /**
   * @brief Итератор по списку связанных страниц
   */
  class Iterator {
  public:
    using iterator_category = std::input_iterator_tag;
    using value_type        = IndexPage;
    using difference_type   = std::ptrdiff_t;
    using pointer           = IndexPage*;
    using reference         = IndexPage&;

    Iterator() = default;
    Iterator(PageChain* chain, int64_t start_offset);

    Iterator(const Iterator& other);
    Iterator& operator=(const Iterator& other);

    Iterator(Iterator&& other) noexcept;
    Iterator& operator=(Iterator&& other) noexcept;

    ~Iterator();

    reference operator*() const;
    pointer operator->() const;

    Iterator& operator++(); // префиксный
    Iterator operator++(int); // постфиксный

    bool operator==(const Iterator& other) const;
    bool operator!=(const Iterator& other) const;

    // запись страницы при переходе итератора
    // на следующую позицию
    void Flush() const;

  private:
    PageChain* chain_ = nullptr;
    int64_t current_offset_ = -1;
    IndexPage* page_ = nullptr;
  };


  /**
   * @brief Констатный итератор
   */
  class ConstIterator {
  public:
    using iterator_category = std::input_iterator_tag;
    using value_type        = IndexPage;
    using difference_type   = std::ptrdiff_t;
    using pointer           = const IndexPage*;
    using reference         = const IndexPage&;

    ConstIterator() = default;
    ConstIterator(const PageChain* chain, int64_t start_offset);

    ConstIterator(const ConstIterator& other);
    ConstIterator& operator=(const ConstIterator& other);

    ConstIterator(ConstIterator&& other) noexcept;
    ConstIterator& operator=(ConstIterator&& other) noexcept;

    ~ConstIterator();

    reference operator*() const;
    pointer operator->() const;

    ConstIterator& operator++();
    ConstIterator operator++(int);

    bool operator==(const ConstIterator& other) const;
    bool operator!=(const ConstIterator& other) const;

  private:
      const PageChain* chain_ = nullptr;
      int64_t current_offset_ = -1;
      const IndexPage* page_ = nullptr;
  };

  Iterator begin();
  Iterator end();

  ConstIterator begin() const;
  ConstIterator end() const;

  ConstIterator cbegin() const;
  ConstIterator cend() const;

  // итератор на последнюю заполненную страницу
  Iterator last_page();


  struct PageChainStats {
    uint64_t pages_count = 0;
    uint64_t records_count = 0;
    uint64_t used_bytes = 0;
  };


  PageChainStats GetStats() const;


private:
  std::fstream& file_;
	int64_t head_offset_; // расположение первого узла в бинарнике
	int32_t M_;

  // загрузка страницы
  // возвращает nullptr 
	IndexPage* LoadPage(int64_t offset) const;  

  // добавить новую страницу в конец цепочки
  // возвращает итератор на нее
  Iterator AddNewPage();
};