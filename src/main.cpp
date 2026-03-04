/**
 * \file main.cpp
 * \brief Точка входа в приложение
 * 
 * Консольное приложение для расчёта медианы цен из CSV-файлов
 * с биржевыми данными.
 */

#include "config_parser.hpp"
#include "csv_reader.hpp"
#include "median_calculator.hpp"
#include "types.hpp"

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <spdlog/spdlog.h>
#include <string>
#include <vector>

#include <boost/program_options.hpp>

namespace po = boost::program_options;
namespace fs = std::filesystem;

namespace csv_median {

/**
 * \brief Класс приложения
 */
class application {
public:
    /**
     * \brief Запустить приложение
     * \param config_path_ Путь к конфигурационному файлу
     * \return Код возврата (0 - успех)
     */
    int run(const fs::path& config_path_) {
        // Инициализация логирования
        init_logging();

        spdlog::info("Запуск приложения csv_median_calculator v1.0.0");
        spdlog::info("Чтение конфигурации: {}", config_path_.string());

        // Парсинг конфигурации
        auto [config_opt, error] = config_parser::parse(config_path_);
        if (!config_opt) {
            spdlog::error("Ошибка конфигурации: {}", error);
            return 1;
        }

        const auto& cfg = *config_opt;

        // Проверяем входную директорию
        if (!fs::exists(cfg.input_dir)) {
            spdlog::error("Входная директория не существует: {}", cfg.input_dir);
            return 1;
        }

        // Создаём выходную директорию
        try {
            if (!fs::exists(cfg.output_dir)) {
                fs::create_directories(cfg.output_dir);
                spdlog::info("Создана выходная директория: {}", cfg.output_dir);
            }
        } catch (const fs::filesystem_error& e) {
            spdlog::error("Не удалось создать выходную директорию: {}", e.what());
            return 1;
        }

        // Читаем все CSV-файлы
        auto records = csv_reader::read_all_files(cfg.input_dir, cfg.filename_masks);
        spdlog::info("Прочитано записей: {}", records.size());

        if (records.empty()) {
            spdlog::warn("Нет данных для обработки");
            return 0;
        }

        // Сортируем по receive_ts с сохранением относительного порядка
        // для записей с одинаковым timestamp (stable_sort)
        spdlog::info("Сортировка данных по receive_ts...");
        std::stable_sort(records.begin(), records.end(),
            [](const trade_record& a, const trade_record& b) {
                return a.receive_ts < b.receive_ts;
            });

        // Вычисляем медиану инкрементально
        spdlog::info("Расчёт медианы...");
        auto results = calculate_median(records);
        spdlog::info("Записано изменений медианы: {}", results.size());

        // Записываем результат
        auto output_path = fs::path(cfg.output_dir) / "median_result.csv";
        if (!write_results(output_path, results)) {
            spdlog::error("Не удалось записать результаты");
            return 1;
        }

        spdlog::info("Результат сохранен: {}", output_path.string());
        spdlog::info("Завершение работы");

        return 0;
    }

private:
    /**
     * \brief Инициализировать логирование
     */
    void init_logging() {
        // Устанавливаем паттерн: [время] [уровень] сообщение
        spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] %v");
        
        // Устанавливаем уровень логирования
#ifdef NDEBUG
        spdlog::set_level(spdlog::level::info);
#else
        spdlog::set_level(spdlog::level::debug);
#endif
    }

    /**
     * \brief Рассчитать медиану инкрементально
     * \param records_ Отсортированные записи
     * \return Вектор результатов (только изменения медианы)
     */
    [[nodiscard]] std::vector<median_result>
    calculate_median(const std::vector<trade_record>& records_) {
        std::vector<median_result> results;
        median_calculator calc;
        
        double prev_median = 0.0;
        bool first = true;

        for (const auto& record : records_) {
            calc.add_price(record.price);
            double current_median = calc.get_median();

            // Записываем только при изменении медианы
            if (first || median_changed(prev_median, current_median)) {
                results.push_back({record.receive_ts, current_median});
                prev_median = current_median;
                first = false;
            }
        }

        return results;
    }

    /**
     * \brief Записать результаты в CSV-файл
     * \param output_path_ Путь к выходному файлу
     * \param results_ Результаты расчёта
     * \return true при успехе
     */
    bool write_results(
        const fs::path& output_path_,
        const std::vector<median_result>& results_
    ) {
        std::ofstream file(output_path_);
        if (!file.is_open()) {
            spdlog::error("Не удалось создать файл: {}", output_path_.string());
            return false;
        }

        // Заголовок
        file << "receive_ts;price_median\n";

        // Данные с форматированием
        file << std::fixed << std::setprecision(8);
        for (const auto& result : results_) {
            file << result.receive_ts << ";" 
                 << result.price_median << "\n";
        }

        return true;
    }
};

} // namespace csv_median

/**
 * \brief Точка входа
 */
int main(int argc, char* argv[]) {
    // Парсинг аргументов командной строки
    po::options_description desc("Опции");
    desc.add_options()
        ("config,cfg", po::value<std::string>()->value_name("path"),
         "Путь к конфигурационному файлу")
        ("help,h", "Показать справку");

    try {
        po::variables_map vm;
        po::store(po::parse_command_line(argc, argv, desc), vm);
        po::notify(vm);

        // Справка
        if (vm.count("help")) {
            std::cout << "Использование: " << argv[0] << " [опции]\n\n";
            std::cout << desc << "\n";
            return 0;
        }

        // Определяем путь к конфигурации
        fs::path config_path;
        if (vm.count("config") || vm.count("cfg")) {
            // Приоритет: -config, затем -cfg
            if (vm.count("config")) {
                config_path = vm["config"].as<std::string>();
            } else {
                config_path = vm["cfg"].as<std::string>();
            }
        } else {
           config_path = fs::path(argv[0]).parent_path() / ".." / "config.toml";
        }

        // Запускаем приложение
        csv_median::application app;
        return app.run(config_path);

    } catch (const po::error& e) {
        std::cerr << "Ошибка аргументов: " << e.what() << "\n";
        std::cerr << "Используйте --help для справки\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "Ошибка: " << e.what() << "\n";
        return 1;
    } catch (...) {
        std::cerr << "Неизвестная ошибка\n";
        return 1;
    }
}