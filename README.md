# Автоматизированная система учёта букмекерской конторы

Консольное приложение на C++20. Работает в Windows 10+, macOS 12+ и Linux.

## Сборка

Нужны компилятор C++20 и CMake 3.20+. Библиотека Argon2 берётся из системы (vcpkg, `brew install argon2`, `libargon2-dev`) либо скачивается с GitHub при первой конфигурации.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ./build/bookmaker [каталог_данных]

В Windows исполняемый файл — `build\bookmaker.exe` (Visual Studio: `build\Release\bookmaker.exe`). Данные хранятся в каталоге `data` рядом с местом запуска.

Первый вход: `admin` / `Admin123!` (пароль нужно сменить).
