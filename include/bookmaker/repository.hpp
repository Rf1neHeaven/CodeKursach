#pragma once
#include "models.hpp"

namespace bookmaker {

template<class T>
class Repository {
    std::vector<T> items_;
public:
    void add(T item) { items_.push_back(std::move(item)); }
    [[nodiscard]] std::vector<T>& all() noexcept { return items_; }
    [[nodiscard]] const std::vector<T>& all() const noexcept { return items_; }
    [[nodiscard]] T* findById(int id) {
        const auto it = std::find_if(items_.begin(), items_.end(), [id](const T& item) { return item.id == id; });
        return it == items_.end() ? nullptr : &*it;
    }
    [[nodiscard]] const T* findById(int id) const {
        const auto it = std::find_if(items_.begin(), items_.end(), [id](const T& item) { return item.id == id; });
        return it == items_.end() ? nullptr : &*it;
    }
    template<class Predicate>
    [[nodiscard]] std::vector<std::reference_wrapper<const T>> filter(Predicate predicate) const {
        std::vector<std::reference_wrapper<const T>> result;
        for (const auto& item : items_) if (predicate(item)) result.emplace_back(std::cref(item));
        return result;
    }
    template<class Compare>
    void sort(Compare compare) { std::sort(items_.begin(), items_.end(), compare); }
    template<class Compare>
    [[nodiscard]] std::vector<T> sortedCopy(Compare compare) const {
        std::vector<T> copy = items_;
        std::sort(copy.begin(), copy.end(), compare);
        return copy;
    }
};
}
