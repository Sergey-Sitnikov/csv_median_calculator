# CSV Median Calculator

Консольное приложение для расчёта медианы цен из CSV-файлов с биржевыми данными.

## Описание

Приложение читает CSV-файлы с историей торгов из указанной директории, объединяет данные в единый поток, вычисляет инкрементальную медиану цен и сохраняет результаты в выходной файл.

## Требования

- **Компилятор:** C++23 (GCC 13+, Clang 16+, MSVC 19.35+)
- **CMake:** 3.23+
- **Boost:** 1.74+ (только Boost.Program_options)
- **Git** (для FetchContent)

### Установка зависимостей

**Ubuntu/Debian:**
```bash
sudo apt update
sudo apt install cmake g++ libboost-program-options-dev