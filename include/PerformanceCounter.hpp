#pragma once

#include <cstdint>

// количество обращений к страницам
namespace performance {

  inline std::uint64_t pages_read = 0;
  inline std::uint64_t pages_written = 0;

  inline void Reset() {
    pages_read = 0;
    pages_written = 0;
  }
}