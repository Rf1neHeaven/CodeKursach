#include "bookmaker/betting_system.hpp"

int main(int argc, char* argv[]) {
    bookmaker::setupConsole();
    std::cout << std::fixed << std::setprecision(2);
    try {

        if (argc > 1) bookmaker::BettingSystem::setDataDirectory(argv[1]);
        bookmaker::BettingSystem::instance().run();
    } catch (const std::exception& e) {
        std::cerr << "Критическая ошибка: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
