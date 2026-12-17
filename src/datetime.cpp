#include "bookmaker/datetime.hpp"
#include <charconv>

namespace bookmaker {

std::string DateTime::now() {
    const auto currentTime = std::chrono::system_clock::now();
    const std::time_t time = std::chrono::system_clock::to_time_t(currentTime);
    std::tm localTime{};
#ifdef _WIN32
    localtime_s(&localTime, &time);
#else
    localtime_r(&time, &localTime);
#endif
    std::ostringstream out;
    out << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S");
    return out.str();
}

bool DateTime::isValidDate(const std::string& value) noexcept {
    return value.size() == 10 && isValidEventDate(value + " 00:00");
}

bool DateTime::isValidEventDate(const std::string& value) noexcept {
    if (value.size() != 16 || value[4] != '-' || value[7] != '-' ||
        value[10] != ' ' || value[13] != ':') return false;

    for (std::size_t i = 0; i < value.size(); ++i) {
        if (i == 4 || i == 7 || i == 10 || i == 13) continue;
        if (value[i] < '0' || value[i] > '9') return false;
    }

    int yearValue{}, monthValue{}, dayValue{}, hourValue{}, minuteValue{};
    const auto parse = [&](std::size_t start, std::size_t length, int& result) {
        const char* first = value.data() + start;
        const char* last = first + length;
        const auto conversion = std::from_chars(first, last, result);
        return conversion.ec == std::errc{} && conversion.ptr == last;
    };
    if (!parse(0, 4, yearValue) || !parse(5, 2, monthValue) ||
        !parse(8, 2, dayValue) || !parse(11, 2, hourValue) ||
        !parse(14, 2, minuteValue)) return false;

    const bool leap = (yearValue % 4 == 0 && yearValue % 100 != 0) || yearValue % 400 == 0;
    static const int daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (yearValue <= 0 || monthValue < 1 || monthValue > 12) return false;
    const int maxDay = daysInMonth[monthValue - 1] + (monthValue == 2 && leap ? 1 : 0);
    return dayValue >= 1 && dayValue <= maxDay && hourValue >= 0 && hourValue <= 23 &&
           minuteValue >= 0 && minuteValue <= 59;
}

}
