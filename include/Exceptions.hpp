#pragma once

#include <stdexcept>


/**
 * @brief Исключение переполнения страницы по памяти или количеству записей
 */
class page_overflow : public std::runtime_error {
public:
	page_overflow(const char* message) 
		: std::runtime_error(message) {}
};