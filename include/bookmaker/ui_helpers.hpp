#pragma once
#include "support.hpp"
#include "datetime.hpp"

namespace bookmaker {

template<class Item, class Key>
auto orderBy(Key key, bool ascending) {
    return [key, ascending](const Item& a, const Item& b) {
        const auto keyA = key(a);
        const auto keyB = key(b);
        if (keyA < keyB) return ascending;
        if (keyB < keyA) return !ascending;
        return a.id < b.id;
    };
}

inline bool ascendingChoice() {
    return Input::integer("1 — по возрастанию, 2 — по убыванию: ", 1, 2) == 1;
}

inline std::string askDate(std::string_view prompt) {
    const std::string value = Input::line(prompt);
    if (!value.empty() && !DateTime::isValidDate(value))
        throw ValidationException("Дата должна иметь формат ГГГГ-ММ-ДД и быть календарно корректной.");
    return value;
}

} // namespace bookmaker
