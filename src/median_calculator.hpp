/**
 * \file median_calculator.hpp
 * \brief Инкрементальный расчёт медианы с использованием двух куч
 * 
 * Алгоритм использует две кучи (max-heap для нижней половины и min-heap 
 * для верхней половины), что позволяет вычислять медиану за O(log n)
 * при добавлении нового элемента.
 */

#ifndef CSV_MEDIAN_CALCULATOR_MEDIAN_CALCULATOR_HPP
#define CSV_MEDIAN_CALCULATOR_MEDIAN_CALCULATOR_HPP

#include "types.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <queue>
//#include <spdlog/spdlog.h>
#include <vector>

namespace csv_median {

/**
 * \brief Калькулятор инкрементальной медианы
 * 
 * Использует алгоритм двух куч для эффективного вычисления медианы
 * при добавлении элементов по одному.
 */
class median_calculator {
public:
    /**
     * \brief Добавить новое значение цены
     * \param price_ Цена для добавления
     */
    void add_price(double price_) noexcept {
        // Добавляем в соответствующую кучу
        if (_lower.empty() || price_ <= _lower.top()) {
            _lower.push(price_);
        } else {
            _upper.push(price_);
        }

        // Балансируем кучи
        rebalance();

        ++_count;
    }

    /**
     * \brief Получить текущую медиану
     * \return Значение медианы
     */
    [[nodiscard]] double get_median() const noexcept {
        if (_count == 0) {
            return 0.0;
        }

        if (_lower.size() > _upper.size()) {
            return _lower.top();
        } else if (_upper.size() > _lower.size()) {
            return _upper.top();
        } else {
            // Чётное количество элементов - среднее двух центральных
            return (_lower.top() + _upper.top()) / 2.0;
        }
    }

    /**
     * \brief Получить количество обработанных значений
     */
    [[nodiscard]] std::size_t count() const noexcept {
        return _count;
    }

    /**
     * \brief Сбросить состояние калькулятора
     */
    void reset() noexcept {
        while (!_lower.empty()) _lower.pop();
        while (!_upper.empty()) _upper.pop();
        _count = 0;
    }

private:
    /**
     * \brief Сбалансировать кучи
     * 
     * Поддерживаем инвариант: размер нижней кучи не более чем на 1
     * больше размера верхней кучи.
     */
    void rebalance() noexcept {
        // Если нижняя куча больше верхней более чем на 1
        while (_lower.size() > _upper.size() + 1) {
            _upper.push(_lower.top());
            _lower.pop();
        }

        // Если верхняя куча больше нижней
        while (_upper.size() > _lower.size()) {
            _lower.push(_upper.top());
            _upper.pop();
        }
    }

    // Max-heap для нижней половины значений
    // Используем std::priority_queue с std::less для max-heap
    std::priority_queue<double> _lower;

    // Min-heap для верхней половины значений
    // Используем std::priority_queue с std::greater для min-heap
    std::priority_queue<double, std::vector<double>, std::greater<double>> _upper;

    std::size_t _count{0};
};

/**
 * \brief Форматировщик для вывода медианы с 8 знаками после запятой
 */
[[nodiscard]] inline std::string format_median(double value_) noexcept {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.8f", value_);
    return buffer;
}

/**
 * \brief Проверить, изменилась ли медиана (с точностью до 8 знаков)
 */
[[nodiscard]] inline bool median_changed(double old_val_, double new_val_) noexcept {
    // Сравниваем с точностью до 8 знаков после запятой
    constexpr double epsilon = 1e-8;
    return std::abs(old_val_ - new_val_) >= epsilon;
}

} // namespace csv_median

#endif // CSV_MEDIAN_CALCULATOR_MEDIAN_CALCULATOR_HPP