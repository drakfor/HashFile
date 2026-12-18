#include <filesystem>
#include <stdexcept>
#include <benchmark/benchmark.h>
#include <algorithm>
#include <random>
#include <string>
#include <vector>
#include "HashFile.hpp"
#include "PerformanceCounter.hpp"


namespace fs = std::filesystem;


class BenchmarkFiles {
public:
  BenchmarkFiles() {
    if (!fs::create_directory(path_)) {
      throw std::runtime_error(
        "Benchmark directory already exists"
      );
    }
  }

  ~BenchmarkFiles() {
    std::error_code ec;
    fs::remove_all(path_, ec);
  }

  std::string IndexPath() const {
    return (path_ / "index.bin").string();
  }

  std::string DataPath() const {
    return (path_ / "data.bin").string();
  }

private:
  fs::path path_ = "hashfile_bench_tmp";
};


static std::vector<std::string> PrepareHashFile(HashFile& hash_file, int32_t N) {

  // подготовка хешированного файла

  std::vector<std::string> keys;
  keys.reserve(N);

  for (int i = 0; i < N; ++i) {
    keys.push_back("key_" + std::to_string(i));

    hash_file.Insert(keys.back(), i);
  }

  // перемешиваем порядок поиска
  std::mt19937 generator(42);

  std::shuffle(
    keys.begin(),
    keys.end(),
    generator
  );

  performance::Reset();

  return keys;
}


static void BM_SearchHit(benchmark::State& state) {
  int N = state.range(0);
  int M = state.range(1);
  int K = state.range(2);

  BenchmarkFiles files;

  HashFile hash_file(
    files.IndexPath(),
    files.DataPath(),
    K,
    M
  );

  std::vector<std::string> keys = PrepareHashFile(hash_file, N);

  std::size_t i = 0;

  performance::Reset();

  for (auto _ : state) {
    auto result = hash_file.Search(keys[i]);

    benchmark::DoNotOptimize(result);

    i = (i + 1) % keys.size();
  }

  // берем среднее значение по всем итерациям
  state.counters["PagesRead/op"] =
    static_cast<double>(performance::pages_read)
      / state.iterations();

  state.counters["Theoretical: N/(M*K)"] =
    static_cast<double>(N) / (M * K);
}


static void BM_Insert(benchmark::State& state) {
  int N = state.range(0);
  int M = state.range(1);
  int K = state.range(2);

  BenchmarkFiles files;

  HashFile hash_file(
    files.IndexPath(),
    files.DataPath(),
    K,
    M
  );

  std::vector<std::string> keys = PrepareHashFile(hash_file, N);

  uint64_t pages_read = 0;
  uint64_t pages_written = 0;

  for (auto _ : state) {
    hash_file.Insert("benchmark_key", 42);

    state.PauseTiming();

    pages_read += performance::pages_read;
    pages_written += performance::pages_written;

    if (!hash_file.Delete("benchmark_key")) {
      state.ResumeTiming();
      state.SkipWithError("Failed to delete key");
      return;
    }

    performance::Reset();

    state.ResumeTiming();
  }

  state.counters["PagesRead/op"] =
    static_cast<double>(pages_read)
    / state.iterations();

  state.counters["PagesWrite/op"] =
    static_cast<double>(pages_written)
    / state.iterations();

  state.counters["Theoretical: N/(M*K)"] =
    static_cast<double>(N) / (M * K);
}


static void BM_Delete(benchmark::State& state) {
  int N = state.range(0);
  int M = state.range(1);
  int K = state.range(2);

  BenchmarkFiles files;

  HashFile hash_file(
    files.IndexPath(),
    files.DataPath(),
    K,
    M
  );

  std::vector<std::string> keys = PrepareHashFile(hash_file, N);

  hash_file.Insert("benchmark_key", 42);

  uint64_t pages_read = 0;
  uint64_t pages_written = 0;

  performance::Reset();

  for (auto _ : state) {
    bool result = hash_file.Delete("benchmark_key");

    benchmark::DoNotOptimize(result);

    state.PauseTiming();

    pages_read += performance::pages_read;
    pages_written += performance::pages_written;

    if (!result) {
      state.ResumeTiming();
      state.SkipWithError("Failed to delete key");
      return;
    }

    // восстанавливаем удалённый элемент
    hash_file.Insert("benchmark_key", 42);

    performance::Reset();

    state.ResumeTiming();
  }

  state.counters["PagesRead/op"] =
    static_cast<double>(pages_read)
    / state.iterations();

  state.counters["PagesWrite/op"] =
    static_cast<double>(pages_written)
    / state.iterations();

  state.counters["Theoretical: N/(M*K)"] =
    static_cast<double>(N) / (M * K);
}


static void BenchmarkArgs(benchmark::internal::Benchmark* b) {
  // исследование зависимости от N и M
  for (int N : {1000, 10000, 100000, 1000000}) {
    for (int M : {10, 100, 1000}) {

      if (N == 1000000 && M == 10) {
        continue;
      }

      b->Args({N, M, 2000});
    }
  }

  // исследование зависимости от K
  for (int K : {50, 100, 200, 500, 1000}) {
    b->Args({100000, 100, K});
  }

  b->ArgNames({"N", "M", "K"});
}


BENCHMARK(BM_SearchHit)
  ->Apply(BenchmarkArgs)
  ->UseRealTime()
  ->Unit(benchmark::kMicrosecond);


BENCHMARK(BM_Insert)
  ->Apply(BenchmarkArgs)
  ->UseRealTime()
  ->Unit(benchmark::kMicrosecond);


BENCHMARK(BM_Delete)
  ->Apply(BenchmarkArgs)
  ->UseRealTime()
  ->Unit(benchmark::kMicrosecond);