#include "DataFile.hpp"


#include <filesystem>


namespace fs = std::filesystem;


DataFile::DataFile(const char* filename) {
	file_.open(filename, std::ios::in | std::ios::out | std::ios::binary);

	// создаем файл если его нету и резервируем место
	// для служебной информации
	if (!file_.is_open()) {

		if (fs::exists(filename)) {
    	throw std::runtime_error("Cannot open data file");
		}

		file_.clear();
    file_.open(filename, std::ios::out | std::ios::binary);
    file_.close();

  	file_.open(filename, std::ios::in | std::ios::out | std::ios::binary);
		SaveServiceInfo();
	}

	file_.seekg(0, std::ios::beg);
	free_spots_.Load(file_);
}


void DataFile::SaveServiceInfo() {
	file_.seekp(0, std::ios::beg);

  if (!file_) {
    throw std::runtime_error("Seek error");
  }

  free_spots_.Save(file_);

  file_.flush();

  if (!file_) {
    throw std::runtime_error("Flush error");
  }
}


uint64_t DataFile::GetValueSize(const Value& value) const {
  return std::visit([](const auto& v) -> uint64_t {
    using T = std::decay_t<decltype(v)>;

    if constexpr (std::is_same_v<T, std::string>) {
      return sizeof(DataType)
           + sizeof(uint32_t)
           + static_cast<uint64_t>(v.size());
    }
    else {
      return sizeof(DataType) + sizeof(T);
    }
  }, value);
}


void DataFile::WriteString(const std::string& str) {
  if (str.size() > std::numeric_limits<uint32_t>::max()) {
    throw std::runtime_error("String is too large");
  }

  uint32_t size = static_cast<uint32_t>(str.size());

  WriteRaw(size);

  file_.write(str.data(), size);

  if (!file_) {
    throw std::runtime_error("String write error");
  }
}


std::string DataFile::ReadString() const {
  uint32_t size = ReadRaw<uint32_t>();

  std::string str(size, '\0');

  file_.read(str.data(), size);

  if (!file_) {
    throw std::runtime_error("String read error");
  }

  return str;
}


DataFile::Value DataFile::Read(uint64_t pos) const {
	if (pos < SERVICE_INFO) {
		throw std::runtime_error("Invalid offset");
	}

	file_.seekg(pos, std::ios::beg);

	if (!file_) {
    throw std::runtime_error("Seek error");
  }

	DataType type = ReadRaw<DataType>();

  switch (type) {
    case DataType::Int:
      return ReadRaw<int>();

    case DataType::Double:
      return ReadRaw<double>();

		case DataType::Bool:
			return ReadRaw<bool>();

    case DataType::String:
			return ReadString();
          

    default:
      throw std::runtime_error("Unknown data type");
  }
}


uint64_t DataFile::Write(const Value& value) {
  uint64_t size = GetValueSize(value);
  uint64_t offset;

  // поиск свободного участка
  auto free_offset = free_spots_.Allocate(size);

  if (free_offset.has_value()) {
    offset = *free_offset;
    file_.seekp(offset, std::ios::beg);
  }
  else {
    file_.seekp(0, std::ios::end);

    auto pos = file_.tellp();

    if (pos == std::streampos(-1)) {
      throw std::runtime_error("Invalid file position");
    }

    offset = static_cast<uint64_t>(pos);
  }

  if (!file_) {
    throw std::runtime_error("Seek error");
  }

  // Сериализация объекта
  std::visit([this](const auto& v) {
    using T = std::decay_t<decltype(v)>;

    if constexpr (std::is_same_v<T, int>) {
      WriteRaw(DataType::Int);
      WriteRaw(v);
    }
    else if constexpr (std::is_same_v<T, double>) {
      WriteRaw(DataType::Double);
      WriteRaw(v);
    }
  	else if constexpr (std::is_same_v<T, bool>) {
      WriteRaw(DataType::Bool);
      WriteRaw(v);
    }
    else if constexpr (std::is_same_v<T, std::string>) {
      WriteRaw(DataType::String);
      WriteString(v);
    }
  }, value);

  file_.flush();

  if (!file_) {
    throw std::runtime_error("Flush error");
  }

  // если использовали свободный блок
  // обновляем служебную информацию
  if (free_offset.has_value()) {
    SaveServiceInfo();
  }

  return offset;
}


bool DataFile::Delete(uint64_t pos) {
  Value val = Read(pos);
  uint64_t size = GetValueSize(val);

  if (!free_spots_.AddBlock(pos, size)) {
    return false;
  }

  SaveServiceInfo();

  return true;
}


uint64_t DataFile::GetFileSize() const {
  auto current_pos = file_.tellg();
  file_.seekg(0, std::ios::end);
  auto end_pos = file_.tellg();
  file_.seekg(current_pos); 
  return static_cast<uint64_t>(end_pos);
}


DataFile::DataFileStats DataFile::GetStats() const {
  DataFileStats stats;

  stats.file_size = GetFileSize();
  stats.free_space 
    = free_spots_.GetFreeMemory();
  stats.free_blocks_count = 
    free_spots_.GetFreeBlockcount();
  stats.largest_free_block = 
    free_spots_.GetBiggestBlockSize();

  return stats;
}