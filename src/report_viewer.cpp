#include "bookmaker/report_viewer.hpp"
#include "bookmaker/ui_helpers.hpp"

namespace bookmaker {

namespace {

std::string betStatusName(BetStatus status) {
    switch (status) {
        case BetStatus::Pending: return "Ожидает";
        case BetStatus::Won: return "Выигрыш";
        case BetStatus::Lost: return "Проигрыш";
        case BetStatus::Returned: return "Возврат";
    }
    return "Неизвестно";
}

std::string paymentTypeName(PaymentType type) {
    return type == PaymentType::Win ? "Выигрыш" : "Возврат";
}

} // namespace

const RegisteredUser* ReportViewer::findAccountById(int id) const {
    const auto it = std::find_if(accounts_.begin(), accounts_.end(),
                                 [id](const auto& a) { return a->id() == id; });
    return it == accounts_.end() ? nullptr : it->get();
}

void ReportViewer::showBets(bool allClients, int clientId) const {
    std::cout << "Фильтр по статусу: 0. Все  1. Ожидают  2. Выигрыш  3. Проигрыш  4. Возврат\n";
    const int statusChoice = Input::integer("Статус: ", 0, 4);
    std::cout << "Сортировка: 1. По дате  2. По сумме\n";
    const int sortChoice = Input::integer("Сортировка: ", 1, 2);
    const bool ascending = ascendingChoice();

    auto rows = bets_.filter([&](const Bet& bet) {
        return (allClients || bet.clientId == clientId) &&
               (statusChoice == 0 || static_cast<int>(bet.status) == statusChoice - 1);
    });
    if (sortChoice == 1) std::sort(rows.begin(), rows.end(), orderBy<Bet>([](const Bet& b) { return b.createdAt; }, ascending));
    else std::sort(rows.begin(), rows.end(), orderBy<Bet>([](const Bet& b) { return b.amount; }, ascending));

    if (rows.empty()) { std::cout << "Ставок не найдено.\n"; return; }
    Kopecks total = 0;
    for (const Bet& b : rows) {
        total += b.amount;
        std::cout << "Ставка #" << b.id;
        if (allClients) {
            const RegisteredUser* owner = findAccountById(b.clientId);
            std::cout << " | клиент: " << (owner ? owner->login() : "?");
        }
        const Event* event = events_.findById(b.eventId);
        std::cout << " | событие #" << b.eventId << (event ? " " + event->title : "") << " | " << b.outcome
                  << " | сумма: " << Text::money(b.amount) << " | коэффициент: " << b.odds
                  << " | статус: " << betStatusName(b.status) << " | выплата: " << Text::money(b.payout)
                  << " | " << b.createdAt << '\n';
    }
    std::cout << "Найдено ставок: " << rows.size() << ", общая сумма ставок: " << Text::money(total) << '\n';
}

void ReportViewer::showPayments(bool allClients, int clientId) const {
    const auto rows = payments_.filter([&](const Payment& p) { return allClients || p.clientId == clientId; });
    if (rows.empty()) { std::cout << "Выплат и возвратов пока нет.\n"; return; }
    Kopecks total = 0;
    for (const Payment& p : rows) {
        total += p.amount;
        std::cout << "Платёж #" << p.id << " | ставка #" << p.betId;
        if (allClients) {
            const RegisteredUser* owner = findAccountById(p.clientId);
            std::cout << " | клиент: " << (owner ? owner->login() : "?");
        }
        std::cout << " | " << paymentTypeName(p.type) << " | сумма: " << Text::money(p.amount) << " | " << p.date << '\n';
    }
    std::cout << "Операций: " << rows.size() << ", на сумму: " << Text::money(total) << '\n';
}

void ReportViewer::showSummary() const {
    const std::string from = askDate("Начало периода ставок ГГГГ-ММ-ДД (Enter — без ограничения): ");
    const std::string to = askDate("Конец периода ставок ГГГГ-ММ-ДД (Enter — без ограничения): ");
    if (!from.empty() && !to.empty() && from > to) throw ValidationException("Начало периода позже его конца.");

    Report report(from, to, DateTime::now());
    for (const Bet& bet : bets_.all()) if (report.covers(bet)) report.add(bet);

    std::ostringstream text;
    text << report;
    std::cout << text.str();
    std::ofstream file(storage_.reportPath(), std::ios::app);
    if (!file) throw StorageException("Не удалось открыть файл отчётов.");
    file << text.str() << '\n';
    file.flush();
    if (!file) throw StorageException("Не удалось записать отчёт.");
    std::cout << "Отчёт сохранён в reports.txt.\n";
}

} // namespace bookmaker
