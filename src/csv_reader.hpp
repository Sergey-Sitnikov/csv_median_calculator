/**
 * \file csv_reader.hpp
 * \brief Чтение и парсинг CSV-файлов с биржевыми данными
 */

#ifndef CSV_MEDIAN_CALCULATOR_CSV_READER_HPP
#define CSV_MEDIAN_CALCULATOR_CSV_READER_HPP

#include "types.hpp"

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <sstream>
//#include <spdlog/spdlog.h>
#include <string>
#include <vector>

namespace csv_median {

/**
 * \brief Читатель CSV-файлов
 */
class csv_reader {
public:
    /**
     * \brief Прочитать все CSV-файлы из директории
     * \param input_dir_ Путь к директории
     * \param filename_masks_ Маски для фильтрации файлов
     * \return Вектор записей из всех файлов
     */
    [[nodiscard]] static std::vector<trade_record>
    read_all_files(
        const std::filesystem::path& input_dir_,
        const std::vector<std::string>& filename_masks_
    ) {
        std::vector<trade_record> all_records;

        // Получаем список файлов и сортируем лексикографически
        auto files = get_csv_files(input_dir_, filename_masks_);
        
        if (files.empty()) {
            spdlog::warn("Не найдено CSV-файлов для обработки");
            return all_records;
        }

        spdlog::info("Найдено файлов: {}", files.size());
        for (const auto& file : files) {
            spdlog::info("  - {}", file.filename().string());
        }

        // Читаем файлы в лексикографическом порядке
        for (const auto& file : files) {
            auto records = read_single_file(file);
            if (records.has_value()) {
                // Добавляем имя файла к записям
                for (auto& rec : *records) {
                    rec.source_file = file.filename().string();
                }
                // Резервируем место для эффективности
                all_records.reserve(all_records.size() + records->size());
                // Перемещаем записи в общий вектор
                std::ranges::move(*records, std::back_inserter(all_records));
                spdlog::debug("Прочитано {} записей из {}", 
                    records->size(), file.filename().string());
            }
        }

        return all_records;
    }

private:
    /**
     * \brief Получить список CSV-файлов с применением фильтров
     */
    [[nodiscard]] static std::vector<std::filesystem::path>
    get_csv_files(
        const std::filesystem::path& input_dir_,
        const std::vector<std::string>& filename_masks_
    ) {
        std::vector<std::filesystem::path> files;

        if (!std::filesystem::exists(input_dir_)) {
            spdlog::error("Входная директория не существует: {}", input_dir_.string());
            return files;
        }

        for (const auto& entry : std::filesystem::directory_iterator(input_dir_)) {
            if (!entry.is_regular_file()) {
                continue;
            }

            auto path = entry.path();
            
            // Проверяем расширение
            if (path.extension() != ".csv") {
                continue;
            }

            auto filename = path.filename().string();

            // Применяем фильтр по маскам
            if (!filename_masks_.empty()) {
                bool matches = false;
                for (const auto& mask : filename_masks_) {
                    if (filename.find(mask) != std::string::npos) {
                        matches = true;
                        break;
                    }
                }
                if (!matches) {
                    continue;
                }
            }

            files.push_back(std::move(path));
        }

        // Сортируем лексикографически по имени файла
        std::ranges::sort(files, [](const auto& a, const auto& b) {
            return a.filename().string() < b.filename().string();
        });

        return files;
    }

    /**
     * \brief Прочитать один CSV-файл
     * \return Вектор записей или nullopt при ошибке
     */
    [[nodiscard]] static std::optional<std::vector<trade_record>>
    read_single_file(const std::filesystem::path& file_path_) {
        std::ifstream file(file_path_);
        if (!file.is_open()) {
            spdlog::error("Не удалось открыть файл: {}", file_path_.string());
            return std::nullopt;
        }

        std::vector<trade_record> records;
        std::string line;
        std::size_t line_num = 0;

        // Читаем заголовок
        if (!std::getline(file, line)) {
            spdlog::error("Пустой файл: {}", file_path_.string());
            return std::nullopt;
        }
        ++line_num;

        // Парсим заголовок для определения типа файла
        auto header = parse_line(line);
        if (header.empty()) {
            spdlog::error("Некорректный заголовок в файле: {}", file_path_.string());
            return std::nullopt;
        }

        // Определяем колонки
        auto columns = parse_header(header);
        if (!columns.has_value()) {
            spdlog::error("Не удалось определить колонки в файле: {}", 
                file_path_.string());
            return std::nullopt;
        }

        // Читаем данные
        while (std::getline(file, line)) {
            ++line_num;
            
            if (line.empty()) {
                continue;
            }

            auto fields = parse_line(line);
            auto record = parse_record(fields, *columns);
            
            if (record.has_value()) {
                records.push_back(std::move(*record));
            } else {
                // При ошибке парсинга - исключаем весь файл
                spdlog::error("Ошибка парсинга строки {} в файле {}: {}", 
                    line_num, file_path_.filename().string(), 
                    record.error);
                return std::nullopt;
            }
        }

        spdlog::info("Файл {} прочитан: {} записей", 
            file_path_.filename().string(), records.size());

        return records;
    }

    /**
     * \brief Разобрать строку CSV на поля
     */
    [[nodiscard]] static std::vector<std::string>
    parse_line(const std::string& line_) {
        std::vector<std::string> fields;
        std::string field;
        bool in_quotes = false;

        for (char c : line_) {
            if (c == '"') {
                in_quotes = !in_quotes;
            } else if (c == ';' && !in_quotes) {
                fields.push_back(std::move(field));
                field.clear();
            } else {
                field += c;
            }
        }
        fields.push_back(std::move(field));

        return fields;
    }

    /**
     * \brief Информация о колонках
     */
    struct column_info {
        int receive_ts{-1};
        int exchange_ts{-1};
        int price{-1};
        int quantity{-1};
        int side{-1};
        int rebuild{-1};  // Опционально
    };

    /**
     * \brief Разобрать заголовок и определить позиции колонок
     */
    [[nodiscard]] static std::optional<column_info>
    parse_header(const std::vector<std::string>& header_) {
        column_info info;

        for (int i = 0; i < static_cast<int>(header_.size()); ++i) {
            std::string col = header_[i];
            // Приводим к нижнему регистру
            std::ranges::transform(col, col.begin(), ::tolower);

            if (col == "receive_ts") {
                info.receive_ts = i;
            } else if (col == "exchange_ts") {
                info.exchange_ts = i;
            } else if (col == "price") {
                info.price = i;
            } else if (col == "quantity") {
                info.quantity = i;
            } else if (col == "side") {
                info.side = i;
            } else if (col == "rebuild") {
                info.rebuild = i;
            }
        }

        // Проверяем обязательные колонки
        if (info.receive_ts < 0 || info.exchange_ts < 0 || 
            info.price < 0 || info.quantity < 0 || info.side < 0) {
            return std::nullopt;
        }

        return info;
    }

    /**
     * \brief Результат парсинга записи
     */
    struct parse_result {
        std::optional<trade_record> value;
        std::string error;
        
        [[nodiscard]] bool has_value() const noexcept { return value.has_value(); }
        [[nodiscard]] trade_record& operator*() noexcept { return *value; }
        [[nodiscard]] const trade_record& operator*() const noexcept { return *value; }
    };

    /**
     * \brief Разобрать запись из полей
     */
    [[nodiscard]] static parse_result
    parse_record(
        const std::vector<std::string>& fields_,
        const column_info& columns_
    ) {
        parse_result result;

        // Проверяем количество полей
        int max_col = std::max({columns_.receive_ts, columns_.exchange_ts, 
                               columns_.price, columns_.quantity, columns_.side});
        if (columns_.rebuild > max_col) {
            max_col = columns_.rebuild;
        }

        if (static_cast<int>(fields_.size()) <= max_col) {
            result.error = std::format("Недостаточно полей: {}, ожидалось {}", 
                fields_.size(), max_col + 1);
            return result;
        }

        trade_record record;

        // Парсим receive_ts
        try {
            record.receive_ts = std::stoll(fields_[columns_.receive_ts]);
        } catch (const std::exception&) {
            result.error = "Некорректное значение receive_ts";
            return result;
        }

        // Парсим exchange_ts
        try {
            record.exchange_ts = std::stoll(fields_[columns_.exchange_ts]);
        } catch (const std::exception&) {
            result.error = "Некорректное значение exchange_ts";
            return result;
        }

        // Парсим price
        try {
            record.price = std::stod(fields_[columns_.price]);
        } catch (const std::exception&) {
            result.error = "Некорректное значение price";
            return result;
        }

        // Парсим quantity
        try {
            record.quantity = std::stod(fields_[columns_.quantity]);
        } catch (const std::exception&) {
            result.error = "Некорректное значение quantity";
            return result;
        }

        // Парсим side
        record.side = fields_[columns_.side];
        if (record.side != "bid" && record.side != "ask") {
            result.error = std::format("Некорректное значение side: {}", record.side);
            return result;
        }

        // Парсим rebuild (опционально)
        if (columns_.rebuild >= 0 && static_cast<int>(fields_.size()) > columns_.rebuild) {
            try {
                record.rebuild = std::stoi(fields_[columns_.rebuild]);
            } catch (const std::exception&) {
                // Не критично, оставляем 0
            }
        }

        result.value = record;
        return result;
    }
};

} // namespace csv_median

#endif // CSV_MEDIAN_CALCULATOR_CSV_READER_HPP