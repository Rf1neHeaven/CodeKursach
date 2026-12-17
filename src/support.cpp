#include "bookmaker/support.hpp"
#include <argon2.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

namespace bookmaker {

namespace {

std::optional<std::int64_t> parseHundredths(std::string text) {
    const auto isSpace = [](char c) { return c == ' ' || c == '\t'; };
    while (!text.empty() && isSpace(text.front())) text.erase(text.begin());
    while (!text.empty() && isSpace(text.back())) text.pop_back();
    std::replace(text.begin(), text.end(), ',', '.');

    const std::size_t dot = text.find('.');
    const std::string whole = text.substr(0, dot);
    std::string fraction = dot == std::string::npos ? std::string() : text.substr(dot + 1);
    if (whole.empty() && fraction.empty()) return std::nullopt;
    if (whole.size() > 12 || fraction.size() > 2) return std::nullopt;
    const auto isDigits = [](const std::string& part) {
        return std::all_of(part.begin(), part.end(), [](char c) { return c >= '0' && c <= '9'; });
    };
    if (!isDigits(whole) || !isDigits(fraction)) return std::nullopt;

    fraction.resize(2, '0');
    const std::int64_t integerPart = whole.empty() ? 0 : std::stoll(whole);
    return integerPart * 100 + std::stoll(fraction);
}

#ifdef _WIN32

std::wstring toWide(const std::string& text) {
    if (text.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    return result;
}

std::string toUtf8(const std::wstring& text) {
    if (text.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                         nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        result.data(), size, nullptr, nullptr);
    return result;
}

class ConsoleOutputBuffer final : public std::streambuf {
    HANDLE handle_;
    std::string pending_;
    char buffer_[2048];

    void flushBuffer() {
        pending_.append(pbase(), static_cast<std::size_t>(pptr() - pbase()));
        setp(buffer_, buffer_ + sizeof(buffer_));

        std::size_t end = pending_.size();
        std::size_t tail = 0;
        while (tail < 3 && tail < end &&
               (static_cast<unsigned char>(pending_[end - 1 - tail]) & 0xC0) == 0x80) ++tail;
        if (tail < end) {
            const auto lead = static_cast<unsigned char>(pending_[end - 1 - tail]);
            const std::size_t need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
            if (tail + 1 < need) end -= tail + 1;
        }
        const std::wstring wide = toWide(pending_.substr(0, end));
        pending_.erase(0, end);
        std::size_t done = 0;
        while (done < wide.size()) {
            DWORD written = 0;
            if (!WriteConsoleW(handle_, wide.data() + done, static_cast<DWORD>(wide.size() - done),
                               &written, nullptr) || written == 0) break;
            done += written;
        }
    }

public:
    explicit ConsoleOutputBuffer(HANDLE handle) : handle_(handle) {
        setp(buffer_, buffer_ + sizeof(buffer_));
    }

protected:
    int_type overflow(int_type ch) override {
        flushBuffer();
        if (!traits_type::eq_int_type(ch, traits_type::eof())) {
            *pptr() = traits_type::to_char_type(ch);
            pbump(1);
        }
        return traits_type::not_eof(ch);
    }
    int sync() override {
        flushBuffer();
        return 0;
    }
};

bool isConsole(HANDLE handle) {
    DWORD mode = 0;
    return handle != INVALID_HANDLE_VALUE && GetConsoleMode(handle, &mode) != 0;
}

bool readConsoleLine(HANDLE handle, std::string& value) {
    std::wstring wide;
    wchar_t chunk[256];
    while (wide.empty() || wide.back() != L'\n') {
        DWORD count = 0;
        if (!ReadConsoleW(handle, chunk, static_cast<DWORD>(std::size(chunk)), &count, nullptr) || count == 0)
            return false;
        wide.append(chunk, count);
    }
    if (wide.front() == L'\x1A') return false;
    while (!wide.empty() && (wide.back() == L'\n' || wide.back() == L'\r')) wide.pop_back();
    value = toUtf8(wide);
    return true;
}

#endif

bool readLine(std::string& value, bool hidden) {
#ifdef _WIN32
    HANDLE handle = GetStdHandle(STD_INPUT_HANDLE);
    if (isConsole(handle)) {
        DWORD mode = 0;
        GetConsoleMode(handle, &mode);
        if (hidden) SetConsoleMode(handle, mode & ~static_cast<DWORD>(ENABLE_ECHO_INPUT));
        const bool ok = readConsoleLine(handle, value);
        if (hidden) {
            SetConsoleMode(handle, mode);
            std::cout << '\n';
        }
        return ok;
    }
#else
    termios oldState{};
    const bool interactive = hidden && isatty(STDIN_FILENO) != 0 && tcgetattr(STDIN_FILENO, &oldState) == 0;
    if (interactive) {
        termios noEcho = oldState;
        noEcho.c_lflag &= static_cast<tcflag_t>(~ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &noEcho);
    }
    const bool ok = static_cast<bool>(std::getline(std::cin, value));
    if (interactive) {
        tcsetattr(STDIN_FILENO, TCSANOW, &oldState);
        std::cout << '\n';
    }
    if (ok && !value.empty() && value.back() == '\r') value.pop_back();
    return ok;
#endif
#ifdef _WIN32

    const bool ok = static_cast<bool>(std::getline(std::cin, value));
    if (ok && !value.empty() && value.back() == '\r') value.pop_back();
    return ok;
#endif
}

}

std::string Text::lowerUtf8(std::string value) {
    for (std::size_t i = 0; i + 1 < value.size(); ++i) {
        const auto first = static_cast<unsigned char>(value[i]);
        if (first != 0xD0) continue;
        const auto second = static_cast<unsigned char>(value[i + 1]);
        if (second >= 0x90 && second <= 0x9F) {
            value[i + 1] = static_cast<char>(second + 0x20);
        } else if (second >= 0xA0 && second <= 0xAF) {
            value[i] = static_cast<char>(0xD1);
            value[i + 1] = static_cast<char>(second - 0x20);
        } else if (second >= 0x80 && second <= 0x8F) {
            value[i] = static_cast<char>(0xD1);
            value[i + 1] = static_cast<char>(second + 0x10);
        }
        ++i;
    }
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return c < 0x80 ? static_cast<char>(std::tolower(c)) : static_cast<char>(c);
    });
    return value;
}

std::string Text::money(Kopecks value) {
    const bool negative = value < 0;
    const std::uint64_t absolute = negative ? 0 - static_cast<std::uint64_t>(value)
                                            : static_cast<std::uint64_t>(value);
    std::string fraction = std::to_string(absolute % 100);
    if (fraction.size() < 2) fraction.insert(fraction.begin(), '0');
    return (negative ? "-" : "") + std::to_string(absolute / 100) + "." + fraction;
}

void setupConsole() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    if (isConsole(GetStdHandle(STD_OUTPUT_HANDLE)))
        std::cout.rdbuf(new ConsoleOutputBuffer(GetStdHandle(STD_OUTPUT_HANDLE)));
    if (isConsole(GetStdHandle(STD_ERROR_HANDLE)))
        std::cerr.rdbuf(new ConsoleOutputBuffer(GetStdHandle(STD_ERROR_HANDLE)));
#endif
}

std::string Input::line(std::string_view prompt) {
    std::cout << prompt << std::flush;
    std::string value;
    if (!readLine(value, false)) throw InputClosedException();
    return value;
}

std::string Input::password(std::string_view prompt) {
    std::cout << prompt << std::flush;
    std::string value;
    if (!readLine(value, true)) throw InputClosedException();
    return value;
}

bool Input::confirm(std::string_view prompt) {
    while (true) {
        const std::string value = Text::lowerUtf8(line(prompt));
        if (value == "д" || value == "да" || value == "y" || value == "yes") return true;
        if (value == "н" || value == "нет" || value == "n" || value == "no") return false;
        std::cout << "Введите «д» (да) или «н» (нет).\n";
    }
}

int Input::integer(std::string_view prompt, int min, int max) {
    while (true) {
        const std::string value = line(prompt);
        try {
            std::size_t pos = 0;
            const int result = std::stoi(value, &pos);
            if (pos == value.size() && result >= min && result <= max) return result;
        } catch (const std::exception&) {
        }
        std::cout << "Введите целое число от " << min << " до " << max << ".\n";
    }
}

int Input::integer(std::string_view prompt) {
    return integer(prompt, std::numeric_limits<int>::min(), std::numeric_limits<int>::max());
}

Kopecks Input::money(std::string_view prompt, Kopecks min, Kopecks max) {
    while (true) {
        const auto parsed = parseHundredths(line(prompt));
        if (parsed && *parsed >= min && *parsed <= max) return *parsed;
        std::cout << "Введите сумму от " << Text::money(min) << " до " << Text::money(max)
                  << " с точностью не более двух знаков после запятой.\n";
    }
}

double Input::odds(std::string_view prompt, double min, double max) {
    const auto lowest = static_cast<std::int64_t>(std::llround(min * 100.0));
    const auto highest = static_cast<std::int64_t>(std::llround(max * 100.0));
    while (true) {
        const auto parsed = parseHundredths(line(prompt));
        if (parsed && *parsed >= lowest && *parsed <= highest) return static_cast<double>(*parsed) / 100.0;
        std::cout << "Введите число от " << Text::money(lowest) << " до " << Text::money(highest)
                  << " с точностью не более двух знаков после запятой.\n";
    }
}

std::string PasswordHasher::hash(std::string_view password) {
    if (password.size() < 8) throw ValidationException("Пароль должен содержать не менее 8 символов.");
    constexpr std::uint32_t timeCost = 3;
    constexpr std::uint32_t memoryCost = 65536;
    constexpr std::uint32_t parallelism = 1;
    constexpr std::uint32_t hashLength = 32;
    constexpr std::uint32_t saltLength = 16;
    std::vector<char> encoded(argon2_encodedlen(timeCost, memoryCost, parallelism,
                                                saltLength, hashLength, Argon2_id));
    std::vector<std::uint8_t> salt(saltLength);
    std::random_device random;
    for (auto& byte : salt) byte = static_cast<std::uint8_t>(random());
    const int result = argon2id_hash_encoded(timeCost, memoryCost, parallelism,
        password.data(), password.size(), salt.data(), salt.size(), hashLength,
        encoded.data(), encoded.size());
    if (result != ARGON2_OK) {
        throw AppException("Не удалось создать хэш пароля: " + std::string(argon2_error_message(result)));
    }
    return std::string(encoded.data());
}

bool PasswordHasher::verify(std::string_view password, const std::string& encodedHash) {
    return argon2id_verify(encodedHash.c_str(), password.data(), password.size()) == ARGON2_OK;
}

}
