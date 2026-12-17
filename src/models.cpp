#include "bookmaker/models.hpp"

namespace bookmaker {

Kopecks payoutFor(Kopecks stake, double odds) {
    return static_cast<Kopecks>(std::llround(static_cast<double>(stake) * odds));
}

std::size_t Person::liveCount_ = 0;

Person::Person(int id, std::string fullName)
    : id_(id), fullName_(std::move(fullName)) {
    if (fullName_.empty()) throw ValidationException("ФИО не может быть пустым.");
    ++liveCount_;
}

Person::~Person() {
    --liveCount_;
}

std::size_t Person::liveCount() noexcept { return liveCount_; }
int Person::id() const noexcept { return id_; }
const std::string& Person::fullName() const noexcept { return fullName_; }

void Person::setFullName(std::string value) {
    if (value.empty()) throw ValidationException("ФИО не может быть пустым.");
    fullName_ = std::move(value);
}

Account::Account(int id, std::string fullName, std::string login,
                 std::string passwordHash, bool active)
    : Person(id, std::move(fullName)), login_(std::move(login)),
      passwordHash_(std::make_unique<std::string>(std::move(passwordHash))), active_(active) {
    if (login_.empty()) throw ValidationException("Логин не может быть пустым.");
}

const std::string& Account::login() const noexcept { return login_; }
const std::string& Account::passwordHash() const noexcept { return *passwordHash_; }
void Account::setPasswordHash(std::string hash) { *passwordHash_ = std::move(hash); }
bool Account::active() const noexcept { return active_; }
void Account::setActive(bool value) noexcept { active_ = value; }

bool Account::checkPassword(std::string_view password) const {
    return PasswordHasher::verify(password, *passwordHash_);
}

void Account::showProfile() const {
    std::cout << "ID: " << id_ << " | ФИО: " << fullName_ << " | Логин: " << login_
              << " | Роль: " << role() << " | Статус: "
              << (active_ ? "активна" : "заблокирована") << '\n';
}

Account::~Account() = default;

Client::Client(int id, std::string fullName, std::string login,
               std::string passwordHash, bool active)
    : RegisteredUser(id, std::move(fullName), std::move(login), std::move(passwordHash), active) {}

std::string Client::role() const { return "Клиент"; }
Role Client::roleType() const noexcept { return Role::Client; }
bool Client::canPlaceBets() const noexcept { return true; }

Administrator::Administrator(int id, std::string fullName, std::string login,
                             std::string passwordHash, bool active)
    : RegisteredUser(id, std::move(fullName), std::move(login), std::move(passwordHash), active) {}

std::string Administrator::role() const { return "Администратор"; }
Role Administrator::roleType() const noexcept { return Role::Administrator; }
bool Administrator::canPlaceBets() const noexcept { return false; }

const Outcome* Event::findOutcome(const std::string& name) const {
    const auto it = std::find_if(outcomes.begin(), outcomes.end(),
                                 [&](const Outcome& outcome) { return outcome.name == name; });
    return it == outcomes.end() ? nullptr : &*it;
}

double Event::maxOdds() const noexcept {
    double best = 0.0;
    for (const auto& outcome : outcomes) best = std::max(best, outcome.odds);
    return best;
}

std::ostream& operator<<(std::ostream& out, const Event& value) {
    return out << value.id << ' ' << static_cast<int>(value.status) << ' '
               << std::quoted(value.sport) << ' ' << std::quoted(value.title) << ' '
               << std::quoted(value.start) << ' ' << std::quoted(value.winningOutcome);
}

std::istream& operator>>(std::istream& in, Event& value) {
    Event parsed;
    int status{};
    if (!(in >> parsed.id >> status >> std::quoted(parsed.sport) >> std::quoted(parsed.title)
             >> std::quoted(parsed.start) >> std::quoted(parsed.winningOutcome))) return in;
    if (status < 0 || status > 2) { in.setstate(std::ios::failbit); return in; }
    parsed.status = static_cast<EventStatus>(status);
    value = std::move(parsed);
    return in;
}

std::ostream& operator<<(std::ostream& out, const Bet& b) {
    return out << b.id << ' ' << b.clientId << ' ' << b.eventId << ' ' << static_cast<int>(b.status) << ' '
               << std::quoted(b.outcome) << ' ' << b.amount << ' ' << b.odds << ' ' << b.payout << ' '
               << std::quoted(b.createdAt);
}

std::istream& operator>>(std::istream& in, Bet& value) {
    Bet parsed;
    int status{};
    if (!(in >> parsed.id >> parsed.clientId >> parsed.eventId >> status >> std::quoted(parsed.outcome)
             >> parsed.amount >> parsed.odds >> parsed.payout >> std::quoted(parsed.createdAt))) return in;
    if (status < 0 || status > 3) { in.setstate(std::ios::failbit); return in; }
    parsed.status = static_cast<BetStatus>(status);
    value = std::move(parsed);
    return in;
}

std::ostream& operator<<(std::ostream& out, const Payment& p) {
    return out << p.id << ' ' << p.betId << ' ' << p.clientId << ' ' << p.amount << ' '
               << std::quoted(p.type == PaymentType::Win ? "Выигрыш" : "Возврат") << ' ' << std::quoted(p.date);
}

std::istream& operator>>(std::istream& in, Payment& value) {
    Payment parsed;
    std::string type;
    if (!(in >> parsed.id >> parsed.betId >> parsed.clientId >> parsed.amount >> std::quoted(type)
             >> std::quoted(parsed.date))) return in;
    if (type == "Выигрыш") parsed.type = PaymentType::Win;
    else if (type == "Возврат") parsed.type = PaymentType::Refund;
    else { in.setstate(std::ios::failbit); return in; }
    value = std::move(parsed);
    return in;
}

Report::Report(std::string from, std::string to, std::string generatedAt)
    : from_(std::move(from)), to_(std::move(to)), generatedAt_(std::move(generatedAt)) {}

bool Report::covers(const Bet& bet) const {
    const std::string day = bet.createdAt.substr(0, 10);
    return (from_.empty() || day >= from_) && (to_.empty() || day <= to_);
}

void Report::add(const Bet& bet) {
    ++total_;
    accepted_ += bet.amount;
    switch (bet.status) {
        case BetStatus::Won:
            ++won_; winnings_ += bet.payout; houseResult_ += bet.amount - bet.payout; break;
        case BetStatus::Lost:
            ++lost_; houseResult_ += bet.amount; break;
        case BetStatus::Pending:
            ++pending_; break;
        case BetStatus::Returned:
            ++returned_; refunds_ += bet.payout; break;
    }
}

std::ostream& operator<<(std::ostream& out, const Report& r) {
    out << "===== СВОДНЫЙ ОТЧЁТ =====\n"
        << "Дата формирования: " << r.generatedAt_ << '\n'
        << "Период ставок: " << (r.from_.empty() ? "с начала" : r.from_) << " — "
        << (r.to_.empty() ? "по настоящее время" : r.to_) << '\n'
        << "Всего ставок: " << r.total_ << '\n'
        << "Выигрышных: " << r.won_ << '\n'
        << "Проигрышных: " << r.lost_ << '\n'
        << "Ожидают расчёта: " << r.pending_ << '\n'
        << "Возвращённых: " << r.returned_ << '\n'
        << "Принято ставок (сумма): " << Text::money(r.accepted()) << '\n'
        << "Выплачено выигрышей: " << Text::money(r.winnings()) << '\n'
        << "Возвращено клиентам: " << Text::money(r.refunds()) << '\n'
        << "Результат конторы по рассчитанным ставкам: " << Text::money(r.houseResult()) << '\n'
        << "========================\n";
    return out;
}

}
