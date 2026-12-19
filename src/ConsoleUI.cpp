#include "ConsoleUI.hpp"


#include <fstream>
#include <random>
#include <iostream>
#include <iomanip>
#include <filesystem>
#include "HashFile.hpp"
#include "Constants.hpp"


namespace fs = std::filesystem;


void ui::PrintMenu() {
	std::cout << R"(======= HashFile ========

1. Добавить запись 
2. Найти запись 
3. Удалить запись 
4. Проверить наличие ключа в файле 
5. Посмотреть информацию о файле
6. Сгенерировать набор данных
0. Выход и закрытие файла
=========================)" << std::endl;
}


void ui::InsertRecord(HashFile& hash_file) {
	std::string key;

	std::cout << "Введите ключ записи: ";
	std::cin >> key;

	std::cout << R"(Выберите тип значения: 
Выберите тип значения:
1. int
2. double
3. bool
4. string

Ваш выбор: 
)";
	int type;
	std::cin >> type;

	std::cout << "Введите значение: ";

	switch (type) {
		case 1: {
			int val;
			std::cin >> val;
			hash_file.Insert(key, val);
			break;
		}
		
		case 2: {
			double val;
			std::cin >> val;
			hash_file.Insert(key, val);
			break;
		}

		case 3: {
			bool val;
			std::cin >> val;
			hash_file.Insert(key, val);
			break;
		}
		
		case 4: {
			std::string val;
			std::cin >> val;
			hash_file.Insert(key, val);
			break;
		}

		default:
			std::cout << "Выбран неккоректный тип данных\n";
			return;
	}

	std::cout << "Запись успешно добавлена\n";
}


void ui::SearchRecord(HashFile& hash_file) {
	std::cout << "Введите ключ записи: ";

	std::string key;
	std::cin >> key;

	auto found = hash_file.Search(key);

	if (found.has_value()) {

		std::cout << "Значение: ";

		std::visit([found](const auto& arg) {
			using T = std::decay_t<decltype(arg)>;

			if constexpr (std::is_same_v<T, bool>) {
				std::cout << std::boolalpha;
				std::cout << arg;
				std::cout << std::noboolalpha << "\n";
			}
			else {
				std::cout << arg << "\n";
			}
		}, *found);
	}
	else{
		std::cout << "Запись не найдена\n";
	}
}


void ui::DeleteRecord(HashFile& hash_file) {
	std::cout << "Введите ключ записи: ";

	std::string key;
	std::cin >> key;

	if (hash_file.Delete(key)) {
		std::cout << "Запись успешно удалена\n";
	}
	else {
		std::cout << "Запись не удалена\n";
	}
}


void ui::ContainsRecord(HashFile& hash_file) {
	std::cout << "Введите ключ записи: ";

	std::string key;
	std::cin >> key;

	if (hash_file.Contains(key)) {
		std::cout << "Запись найдена\n";
	}
	else {
		std::cout << "Запись не найдена\n";
	}
}


void ui::ShowStatistics(HashFile& hash_file) {
  const auto stats = hash_file.GetStats();

  const auto& index = stats.index;
  const auto& data = stats.data;

  double avg_chain_length = index.K > 0
    ? static_cast<double>(index.pages_count) / index.K
    : 0.0;

  double avg_records_per_page = index.pages_count > 0
    ? static_cast<double>(index.records_count) / index.pages_count
    : 0.0;

  double page_utilization = index.M > 0 && index.pages_count > 0
    ? avg_records_per_page / index.M * 100.0
    : 0.0;

  double memory_utilization = index.pages_count > 0
    ? static_cast<double>(index.used_bytes) /
        (index.pages_count * constants::PAGE_SIZE) * 100.0
    : 0.0;

  auto flags = std::cout.flags();
  auto precision = std::cout.precision();

  std::cout << std::fixed << std::setprecision(4);

  std::cout
    << "\n========== HashFile statistics ==========\n"

    << "\nGeneral information:\n"
    << "File size:              " << index.file_size << " B\n"
    << "Records count:          " << index.records_count << '\n'
    << "Segments (K):           " << index.K << '\n'
    << "Page capacity (M):      " << index.M << '\n'
    << "Page size:              " << constants::PAGE_SIZE << " B\n"

    << "\nIndex file statistics:\n"
    << "Total pages:            " << index.pages_count << '\n'
    << "Empty segments:         " << index.empty_segments << '\n'
    << "Average chain length:   " << avg_chain_length << '\n'
    << "Maximum chain length:   " << index.max_chain_length << '\n'
    << "Average records/page:   " << avg_records_per_page << '\n'
    << "Page utilization:       " << page_utilization << "%\n"
    << "Memory utilization:     " << memory_utilization << "%\n"

    << "\nData file statistics:\n"
    << "File size:              " << data.file_size << " B\n"
    << "Free blocks count:      " << data.free_blocks_count << '\n'
    << "Free space:             " << data.free_space << " B\n"
    << "Largest free block:     " << data.largest_free_block << " B\n"

    << "\n=========================================\n";

  std::cout.flags(flags);
  std::cout.precision(precision);
}


void ui::GenerateTestData(HashFile& hash_file, std::size_t count) {
  std::mt19937 generator(42);

  std::uniform_int_distribution<int> int_dist(-10000, 10000);
  std::uniform_real_distribution<double> double_dist(-10000.0, 10000.0);
  std::bernoulli_distribution bool_dist(0.5);

  std::size_t inserted = 0;
  std::size_t index = 0;

  while (inserted < count) {
    std::string key = "test_key_" + std::to_string(index++);

    if (hash_file.Contains(key)) {
      continue;
    }

    HashFile::Value value;

    switch (inserted % 4) {
      case 0:
        value = int_dist(generator);
        break;

      case 1:
        value = double_dist(generator);
        break;

      case 2:
        value = bool_dist(generator);
        break;

      case 3:
        value = std::string("test_string_")
              + std::to_string(int_dist(generator));
        break;
    }

    hash_file.Insert(key, value);

    ++inserted;
  }

  std::cout << "Сгенерировано  " << inserted << " записей\n";
}



void ui::RunMenu(HashFile& hash_file) {
  int command;

	while (true) {
		PrintMenu();

		std::cout << "Введите команду: ";

		if (!(std::cin >> command)) {
      if (std::cin.eof()) {
        return;
      }

      std::cin.clear();

      std::cout << "Invalid command\n";
      continue;
    }
		
		try {
      switch (command) {
        case 1:
          InsertRecord(hash_file);
          break;

        case 2:
          SearchRecord(hash_file);
          break;

        case 3:
          DeleteRecord(hash_file);
          break;

        case 4:
          ContainsRecord(hash_file);
          break;
				
				case 5:
					ShowStatistics(hash_file);
					break;

				case 6:
					std::cout << "Введите количество записей для генерации: ";
					std::size_t i;
					std::cin >> i;
					GenerateTestData(hash_file, i);
					break;

        case 0:
          return;

        default:
          std::cout << "Unknown command\n";
      }
    }
    catch (const std::exception& e) {
      std::cerr << "Error: " << e.what() << '\n';
    }
	}
}


void ui::Run() {
	const fs::path storage_dir = "data";

	fs::create_directories(storage_dir);

  while (true) {
    std::cout
      << "\n========== HashFile ==========\n"
      << "1. Создать новый файл\n"
      << "2. Открыть существующий файл\n"
      << "0. Выход\n"
      << "\nВыбранная опция: ";

    std::string command;

    if (!std::getline(std::cin, command)) {
      return;
    }

    if (command == "0") {
      return;
    }

    if (command != "1" && command != "2") {
      std::cout << "Invalid command\n";
      continue;
    }

    std::string index_filename;
    std::string data_filename;

    std::cout << "Имя индексного файла ";
    if (!std::getline(std::cin, index_filename)) {
      return;
    }

    std::cout << "Имя файла данных: ";
    if (!std::getline(std::cin, data_filename)) {
      return;
    }

		index_filename = (storage_dir / index_filename).string();
		data_filename = (storage_dir / data_filename).string();

    try {
      if (index_filename.empty() || data_filename.empty()) {
        throw std::invalid_argument("Filename cannot be empty");
      }

      if (fs::weakly_canonical(index_filename) ==
          fs::weakly_canonical(data_filename)) {
        throw std::invalid_argument("Filenames must be different");
      }

      int K = -1;
      int M = -1;

      if (command == "1") {
        if (fs::exists(index_filename) ||
            fs::exists(data_filename)) {
          throw std::runtime_error("File already exists");
        }

        std::cout << "Введите K и M: ";

        std::string params;

        if (!std::getline(std::cin, params)) {
          return;
        }

        std::istringstream input(params);

        if (!(input >> K >> M) ||
            K <= 0 || M <= 0) {
          throw std::invalid_argument("Invalid K or M");
        }
      }
      else {
        if (!fs::is_regular_file(index_filename) ||
            !fs::is_regular_file(data_filename)) {
          throw std::runtime_error("Required files do not exist");
        }

        if (fs::equivalent(index_filename, data_filename)) {
          throw std::runtime_error("Files must be different");
        }
      }

      HashFile hash_file(
        index_filename,
        data_filename,
        K,
        M
      );

      std::cout << "\nФайл успешно открыт\n";

      RunMenu(hash_file);
    }
    catch (const std::exception& e) {
      std::cerr << "Error: " << e.what() << '\n';
    }
  }
}