#pragma once
#include "HashFile.hpp"


namespace ui {
  void PrintMenu();
	void InsertRecord(HashFile& hash_file);
	void SearchRecord(HashFile& hash_file);
	void DeleteRecord(HashFile& hash_file);
	void ContainsRecord(HashFile& hash_file);
	void ShowStatistics(HashFile& hash_file);
	void RunMenu(HashFile& hash_file);
	void GenerateTestData(HashFile& hash_file, std::size_t count);
	void Run();
}