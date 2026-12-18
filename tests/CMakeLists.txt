include(FetchContent)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
)

FetchContent_MakeAvailable(googletest)

add_executable(tests
    DataFileTests.cpp
    FreeBlockManagerTests.cpp
    HashFileTests.cpp
    IndexPageTests.cpp
    PageChainTests.cpp
    IndexFileTests.cpp
)

# FreeBlockManager — закрытый вложенный класс DataFile.
set_source_files_properties(FreeBlockManagerTests.cpp PROPERTIES
    COMPILE_OPTIONS "-fno-access-control"
)

target_link_libraries(tests PRIVATE
    core
    GTest::gtest_main
)

include(GoogleTest)

gtest_discover_tests(tests)

add_executable(index_file_tests
    IndexFileTests.cpp
    ../src/IndexFile.cpp
)
target_link_libraries(index_file_tests PRIVATE core GTest::gtest_main)
gtest_discover_tests(index_file_tests)
