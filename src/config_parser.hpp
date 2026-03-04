/**
 * \file config_parser.hpp
 * \brief Парсер конфигурационного файла TOML
 */

#ifndef CSV_MEDIAN_CALCULATOR_CONFIG_PARSER_HPP
#define CSV_MEDIAN_CALCULATOR_CONFIG_PARSER_HPP

#include "types.hpp"

#include <filesystem>
#include <format>
#include <optional>
#include <spdlog/spdlog.h>
#include <toml++/toml.hpp>

namespace csv_median {

/**
 * \brief Парсер конфигурационного файла
 */
class config_parser {
public:
    /**
     * \brief Разобрать конфигурационный файл
     * \param config_path_ Путь к файлу конфигурации
     * \return Конфигурация или сообщение об ошибке
     */
    [[nodiscard]] static std::tuple<std::optional<config>, std::string>
    parse(const std::filesystem::path& config_path_) noexcept {
        config cfg;

        // Проверяем существование файла
        if (!std::filesystem::exists(config_path_)) {
            return {std::nullopt, 
                std::format("Файл конфигурации не найден: {}", config_path_.string())};
        }

        try {
            // Парсим TOML
            auto tbl = toml::parse_file(config_path_.string());

            // Получаем секцию [main]
            auto main_section = tbl["main"];
            if (!main_section) {
                return {std::nullopt, "Отсутствует секция [main] в конфигурации"};
            }

            // Обязательный параметр: input
            auto input = main_section["input"].value<std::string>();
            if (!input) {
                return {std::nullopt, "Отсутствует обязательный параметр 'input'"};
            }
            cfg.input_dir = *input;

            // Опциональный параметр: output
            auto output = main_section["output"].value<std::string>();
            if (output) {
                cfg.output_dir = *output;
            } else {
                // По умолчанию - директория 'output' в текущей рабочей директории
                cfg.output_dir = "output";
            }

            // Опциональный параметр: filename_mask
            auto masks = main_section["filename_mask"];
            if (masks && masks.is_array()) {
                auto& arr = *masks.as_array();
                for (const auto& elem : arr) {
                    auto mask = elem.value<std::string>();
                    if (mask) {
                        cfg.filename_masks.push_back(*mask);
                    }
                }
            }

            // Формируем строку масок для логирования
            std::string masks_str;
            for (std::size_t i = 0; i < cfg.filename_masks.size(); ++i) {
                if (i > 0) masks_str += ", ";
                masks_str += cfg.filename_masks[i];
            }

            spdlog::info("Конфигурация загружена:");
            spdlog::info("  input_dir: {}", cfg.input_dir);
            spdlog::info("  output_dir: {}", cfg.output_dir);
            spdlog::info("  filename_masks: [{}]", 
                cfg.filename_masks.empty() ? "пусто" : masks_str);

            return {cfg, ""};

        } catch (const toml::parse_error& err) {
            return {std::nullopt, 
                std::format("Ошибка парсинга TOML: {}", err.what())};
        } catch (const std::exception& e) {
            return {std::nullopt, 
                std::format("Ошибка чтения конфигурации: {}", e.what())};
        }
    }
};

} // namespace csv_median

#endif // CSV_MEDIAN_CALCULATOR_CONFIG_PARSER_HPP