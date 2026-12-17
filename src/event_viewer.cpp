#include "bookmaker/event_viewer.hpp"
#include "bookmaker/ui_helpers.hpp"

namespace bookmaker {

namespace {

std::string eventStatusName(EventStatus status) {
    switch (status) {
        case EventStatus::Upcoming: return "Предстоящее";
        case EventStatus::Finished: return "Завершено";
        case EventStatus::Cancelled: return "Отменено";
    }
    return "Неизвестно";
}

} // namespace

void EventViewer::print(const Event& e) const {
    std::cout << "\n[" << e.id << "] " << e.sport << " | " << e.title << " | " << e.start
              << " | " << eventStatusName(e.status);
    if (e.status == EventStatus::Finished) std::cout << " | победил исход: " << e.winningOutcome;
    std::cout << '\n';
    for (const auto& o : e.outcomes) std::cout << "   " << o.name << " — коэффициент " << o.odds << '\n';
}

void EventViewer::showAll() const {
    if (events_.all().empty()) { std::cout << "Событий пока нет.\n"; return; }
    for (const auto& e : events_.all()) print(e);
}

void EventViewer::search() const {
    const std::string query = Text::lowerUtf8(Input::line("Введите часть названия (участников) или вида спорта: "));
    if (query.empty()) throw ValidationException("Поисковый запрос не может быть пустым.");
    const auto contains = [&](const std::string& value) {
        return Text::lowerUtf8(value).find(query) != std::string::npos;
    };
    const auto matches = events_.filter([&](const Event& event) {
        return contains(event.title) || contains(event.sport);
    });
    if (matches.empty()) { std::cout << "Совпадений не найдено.\n"; return; }
    for (const Event& event : matches) print(event);
}

void EventViewer::browse() const {
    std::cout << "\n--- СОРТИРОВКА И ФИЛЬТРАЦИЯ СОБЫТИЙ ---\n"
                 "1. Сортировка по дате проведения\n2. Сортировка по названию\n"
                 "3. Сортировка по максимальному коэффициенту\n4. Фильтр по виду спорта\n"
                 "5. Фильтр по статусу\n6. Фильтр по периоду проведения\n0. Назад\n";
    const int choice = Input::integer("Выбор: ", 0, 6);
    if (choice == 0) return;

    if (choice >= 1 && choice <= 3) {
        const bool ascending = ascendingChoice();
        std::vector<Event> sorted;
        if (choice == 1) sorted = events_.sortedCopy(orderBy<Event>([](const Event& e) { return e.start; }, ascending));
        else if (choice == 2) sorted = events_.sortedCopy(orderBy<Event>([](const Event& e) { return Text::lowerUtf8(e.title); }, ascending));
        else sorted = events_.sortedCopy(orderBy<Event>([](const Event& e) { return e.maxOdds(); }, ascending));
        if (sorted.empty()) std::cout << "Событий пока нет.\n";
        for (const Event& event : sorted) print(event);
        return;
    }

    std::vector<std::reference_wrapper<const Event>> matches;
    if (choice == 4) {
        if (sports_.empty()) { std::cout << "Видов спорта пока нет.\n"; return; }
        for (std::size_t i = 0; i < sports_.size(); ++i) std::cout << i + 1 << ". " << sports_[i] << '\n';
        const int index = Input::integer("Вид спорта: ", 1, static_cast<int>(sports_.size()));
        const std::string sport = sports_[static_cast<std::size_t>(index - 1)];
        matches = events_.filter([&](const Event& e) { return e.sport == sport; });
    } else if (choice == 5) {
        std::cout << "1. Предстоящие\n2. Завершённые\n3. Отменённые\n";
        const int status = Input::integer("Статус: ", 1, 3);
        const auto wanted = static_cast<EventStatus>(status - 1);
        matches = events_.filter([wanted](const Event& e) { return e.status == wanted; });
    } else {
        const std::string from = askDate("Начало периода ГГГГ-ММ-ДД (Enter — без ограничения): ");
        const std::string to = askDate("Конец периода ГГГГ-ММ-ДД (Enter — без ограничения): ");
        if (!from.empty() && !to.empty() && from > to) throw ValidationException("Начало периода позже его конца.");
        matches = events_.filter([&](const Event& e) {
            const std::string day = e.start.substr(0, 10);
            return (from.empty() || day >= from) && (to.empty() || day <= to);
        });
    }
    if (matches.empty()) { std::cout << "Подходящих событий нет.\n"; return; }
    for (const Event& event : matches) print(event);
}

} // namespace bookmaker
