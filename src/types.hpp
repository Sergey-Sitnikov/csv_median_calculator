/**
 * \file types.hpp
 * \brief Базовые типы и структуры данных
 */

#ifndef CSV_MEDIAN_CALCULATOR_TYPES_HPP
#define CSV_MEDIAN_CALCULATOR_TYPES_HPP

#include <cstdint>
#include <string>
#include <vector>

namespace csv_median {

/**
 * \brief Запись из CSV-файла
 */
struct trade_record {
    std::int64_t receive_ts{0};    ///< Временная метка получения (микросекунды)
    std::int64_t exchange_ts{0};   ///< Временная метка биржи (микросекунды)
    double price{0.0};              ///< Цена
    double quantity{0.0};           ///< Объём
    std::string side;               ///< Сторона (bid/ask)
    int rebuild{0};                 ///< Флаг перестроения (только для level)
    std::string source_file;        ///< Имя файла-источника (для отладки)
};

/**
 * \brief Результат расчёта медианы
 */
struct median_result {
    std::int64_t receive_ts{0};
    double price_median{0.0};
};

/**
 * \brief Конфигурация приложения
 */
struct config {
    std::string input_dir;              ///< Путь к входной директории
    std::string output_dir;             ///< Путь к выходной директории
    std::vector<std::string> filename_masks;  ///< Маски имён файлов
};

} // namespace csv_median

#endif // CSV_MEDIAN_CALCULATOR_TYPES_HPP