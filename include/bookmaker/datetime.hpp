#pragma once
#include "common.hpp"

namespace bookmaker {
class DateTime {
public:
    static std::string now();

    [[nodiscard]] static bool isValidEventDate(const std::string& value) noexcept;

    [[nodiscard]] static bool isValidDate(const std::string& value) noexcept;
};
}
