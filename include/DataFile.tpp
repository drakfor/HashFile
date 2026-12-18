template<typename T>
void DataFile::WriteRaw(const T& value) {
	// проверка можно ли представить этот тип данных
	// как байтовый массив
  static_assert(std::is_trivially_copyable_v<T>);

  file_.write(
    reinterpret_cast<const char*>(&value),
    sizeof(T)
  );

  if (!file_) {
    throw std::runtime_error("Write error");
  }
}


template<typename T>
T DataFile::ReadRaw() const {
  static_assert(std::is_trivially_copyable_v<T>);

  T value{};

  file_.read(
    reinterpret_cast<char*>(&value),
    sizeof(T)
  );

  if (!file_) {
    throw std::runtime_error("Read error");
  }

  return value;
}