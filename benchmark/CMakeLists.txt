include(FetchContent)

set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    googlebenchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG v1.9.4
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(googlebenchmark)

add_executable(hashfile_benchmarks
    HashFileBenchmark.cpp
)

target_link_libraries(hashfile_benchmarks PRIVATE
    core
    benchmark::benchmark_main
)