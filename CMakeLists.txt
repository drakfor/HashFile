cmake_minimum_required(VERSION 3.20)

project(Database LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(core STATIC
    src/DataFile/DataFile.cpp
    src/DataFile/FreeBlockManager.cpp
    src/IndexPage/IndexPage.cpp
    src/IndexPage/StringKey.cpp
    src/PageChain/PageChain.cpp
    src/PageChain/Iterator.cpp
    src/PageChain/ConstIterator.cpp
    src/HashFile.cpp
    src/IndexFile.cpp
    src/ConsoleUI.cpp
)

target_include_directories(core PUBLIC include)

add_executable(main app/main.cpp)

target_link_libraries(main PRIVATE core)

include(CTest)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

option(BUILD_BENCHMARKS "Build benchmarks" OFF)

if(BUILD_BENCHMARKS)
    add_subdirectory(benchmark)
endif()


# Сборка тестов: cmake --build build --target tests -j
# Сборка бенчмарков: cmake --build build --target hashfile_benchmarks -j
