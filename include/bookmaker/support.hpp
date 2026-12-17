#pragma once
#include "common.hpp"

namespace bookmaker {

class AppException : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class ValidationException final : public AppException {
public:
    using AppException::AppException;
};

class StorageException final : public AppException {
public:
    using AppException::AppException;
};

class InputClosedException final : public AppException {
public:
    InputClosedException() : AppException("Ввод завершён.") {}
};

class Text {
public:

    [[nodiscard]] static std::string lowerUtf8(std::string value);

    [[nodiscard]] static std::string money(Kopecks value);
};

void setupConsole();

class Input {
public:
    static std::string line(std::string_view prompt);
    static std::string password(std::string_view prompt);
    static bool confirm(std::string_view prompt);
    static int integer(std::string_view prompt, int min, int max);
    static int integer(std::string_view prompt);

    static Kopecks money(std::string_view prompt, Kopecks min = 1, Kopecks max = 100'000'000'000);

    static double odds(std::string_view prompt, double min, double max);
};

class PasswordHasher {
public:
    static std::string hash(std::string_view password);
    static bool verify(std::string_view password, const std::string& encodedHash);
};

}
