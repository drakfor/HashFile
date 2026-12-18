#pragma once


#include <fstream>
#include <variant>
#include <string>
#include <cstdint>
#include <stdexcept>
#include <optional>


/**
 * @brief Класс бинарного файла с основными данными
 * @details Сам контролирует открытие и закрытие файла внутри себя
 */
class DataFile {
public:
	using Value = std::variant<int, double, bool, std::string>;

	/**
	 * @brief Конструктор
	 * @param[in] filename имя файла
	 * @param[in] mode параметр открытия
	 * @details параметр открытия добавляется к std::ios::binary
	 */
	DataFile(const char* filename);


	/**
	 * @brief Чтение записи из бинарного файла
	 * @param[in] pos позиция записи в файле
	 */
	Value Read(uint64_t pos) const;


	/**
	 * @brief Запись элемента в файл
	 * @param[in] value элемент
	 * @return позиция записи в файле
	 */
	std::uint64_t Write(const Value& value);


	/**
	 * @brief Удаление записи из файла
	 * @param[in] pos позиция записи в файле
	 * @return true если файл успешно удален иначе false
	 */
	bool Delete(uint64_t pos);


	struct DataFileStats {
		uint64_t file_size = 0;
		uint64_t free_space = 0;
		uint64_t free_blocks_count = 0;
		uint64_t largest_free_block = 0;
	};


	DataFileStats GetStats() const;


private:


	static constexpr int32_t SERVICE_INFO = 4100;	

	// класс кодов типов данных
	// записываются перед данными первым байтом
	enum class DataType : uint8_t {
		Int,
		Double,
		Bool,
		String
	};


	class FreeBlockManager {
	public:

	  /**
		 * @brief Добавляет новый пустой блок в массив
		 * @param[in] offset начало блока
		 * @param[in] size размер блока
		 * @return true если блок вставился иначе false
		 * @details сохраняет порядок по месту смещения
		 */
		bool AddBlock(std::uint64_t offset, std::uint64_t size);


		/**
		 * @brief Резервирование памяти под запись
		 * @param[in] size размер записи
		 * @return nullopt если среди пустых ячеек нету места 
		 * 				 если место есть возвращает позицию для записи
		 */
		std::optional<uint64_t> Allocate(std::uint64_t size);


		/**
		 * @brief Работа класса с файлами
		 * @details записывается 4100 байт служебной информации
		 * 					сереализирует и десереализирует сам себя
		 */
		void Load(std::istream& file);
    void Save(std::ostream& file) const;


		bool is_full();
		bool is_empty();

		uint64_t GetFreeBlockcount() const;
		uint64_t GetFreeMemory() const;
		uint64_t GetBiggestBlockSize() const;


	private:

		struct FreeBlock {
			std::uint64_t offset_ = 0;
			std::uint64_t size_ = 0;
		};

		static constexpr std::size_t CAPACITY = 256;
		static constexpr uint64_t MIN_BLOCK_SIZE = 5;

		FreeBlock blocks_[CAPACITY] {};
		uint32_t count_ = 0; // счетчик свободных ячеек

		// слияние всех соседних в памяти блоков
		void MergeBlocks();
		
		// удаление блока по индексу
		void RemoveBlock(int32_t i);
	};


	// запись служебной информации
	void SaveServiceInfo();

	// полный размер записи в файл
	uint64_t GetValueSize(const Value& value) const;

	template< typename T >
	T ReadRaw() const;

	template< typename T >
	void WriteRaw(const T& value);

	// работа со строками вынесена в отдельные методы
	void WriteString(const std::string& str);
	std::string ReadString() const;


	uint64_t GetFileSize() const;

	
	mutable std::fstream file_;
	FreeBlockManager free_spots_; // свободные места на месте ранее удаленных элементов
};


#include "DataFile.tpp"