#pragma once


#include <cstdint>

namespace constants {

	// недопустимое смещение внутри файла с данными
	// если поиск возвращает его значение то ключ не найден
  inline constexpr std::uint64_t INVALID_OFFSET = 0;

	// размер одной страницы в индексном файле
  inline constexpr std::uint64_t PAGE_SIZE = 16 * 1024;

}