#include "bookmaker/betting_system.hpp"
#include "bookmaker/data_validator.hpp"
#include "bookmaker/ui_helpers.hpp"

namespace bookmaker {

namespace {

fs::path& configuredDirectory() { static fs::path directory = "data"; return directory; }
bool& instanceCreated() { static bool created = false; return created; }

constexpr int kMaxId = std::numeric_limits<int>::max();

template<class Action>
void guarded(Action&& action) {
    try {
        action();
    } catch (const InputClosedException&) {
        throw;
    } catch (const AppException& e) {
        std::cout << "Ошибка: " << e.what() << '\n';
    }
}

}

void BettingSystem::setDataDirectory(fs::path directory) {
    if (instanceCreated()) throw AppException("Каталог данных нельзя изменить после запуска системы.");
    configuredDirectory() = std::move(directory);
}

BettingSystem& BettingSystem::instance() {
    static BettingSystem system([] { instanceCreated() = true; return configuredDirectory(); }());
    return system;
}

BettingSystem::BettingSystem(fs::path dataDirectory) : storage_(std::move(dataDirectory)) {
    load();
    bootstrapAdministrator();
}

void BettingSystem::load() {
    current_ = nullptr;
    accounts_.clear();
    events_ = Repository<Event>{};
    bets_ = Repository<Bet>{};
    payments_ = Repository<Payment>{};
    sports_.clear();
    nextAccountId_ = nextEventId_ = nextBetId_ = nextPaymentId_ = 1;
    storage_.loadAccounts(accounts_);
    storage_.loadEvents(events_);
    storage_.loadOutcomes(events_);
    storage_.loadBets(bets_);
    storage_.loadPayments(payments_);
    storage_.loadSports(sports_);
    DataValidator(accounts_, sports_, events_, bets_, payments_).validate();
    for (const auto& a : accounts_) nextAccountId_ = std::max(nextAccountId_, a->id() + 1);
    for (const auto& e : events_.all()) nextEventId_ = std::max(nextEventId_, e.id + 1);
    for (const auto& b : bets_.all()) nextBetId_ = std::max(nextBetId_, b.id + 1);
    for (const auto& p : payments_.all()) nextPaymentId_ = std::max(nextPaymentId_, p.id + 1);
}

void BettingSystem::saveAll() {
    const int currentId = current_ ? current_->id() : 0;
    try {
        storage_.transaction([this] {
            storage_.saveAccounts(accounts_);
            storage_.saveEvents(events_);
            storage_.saveBets(bets_);
            storage_.savePayments(payments_);
            storage_.saveSports(sports_);
            storage_.saveOutcomes(events_);
        });
    } catch (const std::exception& saveError) {
        try {
            load();
            if (currentId != 0) {
                const auto it = std::find_if(accounts_.begin(), accounts_.end(),
                    [currentId](const auto& account) { return account->id() == currentId; });
                if (it != accounts_.end() && (*it)->active()) current_ = it->get();
            }
        } catch (const std::exception& restoreError) {
            throw StorageException(std::string("Не удалось сохранить данные и восстановить состояние приложения: ") +
                                   restoreError.what());
        }
        throw StorageException(std::string("Изменения не сохранены и отменены. ") + saveError.what());
    }
}

void BettingSystem::bootstrapAdministrator() {
    const bool exists = std::any_of(accounts_.begin(), accounts_.end(),
        [](const auto& a) { return a->roleType() == Role::Administrator; });
    if (exists) return;
    accounts_.push_back(std::make_unique<Administrator>(nextAccountId_++, "Главный администратор", "admin",
                                                         PasswordHasher::hash("Admin123!")));
    saveAll();
    std::cout << "Создана начальная учётная запись администратора: admin / Admin123!\n"
                 "После первого входа измените пароль.\n\n";
}

RegisteredUser* BettingSystem::findAccount(const std::string& login) const {
    const auto it = std::find_if(accounts_.begin(), accounts_.end(),
                                 [&](const auto& a) { return a->login() == login; });
    return it == accounts_.end() ? nullptr : it->get();
}

Role BettingSystem::currentRole() const {
    if (!current_) throw AppException("Необходимо войти в систему.");
    return current_->roleType();
}

void BettingSystem::requireAdmin() const {
    if (currentRole() != Role::Administrator) throw AppException("Операция доступна только администратору.");
}

void BettingSystem::requireClient() const {
    if (currentRole() != Role::Client || !current_->canPlaceBets())
        throw AppException("Операция доступна только клиенту.");
}

bool BettingSystem::sportExists(const std::string& sport) const {
    return std::find(sports_.begin(), sports_.end(), sport) != sports_.end();
}

void BettingSystem::ensureSport(const std::string& sport) {
    if (!sportExists(sport)) sports_.push_back(sport);
}

std::string BettingSystem::askNewPassword() const {
    const std::string password = Input::password("Новый пароль (не менее 8 символов): ");
    if (password.size() < 8) throw ValidationException("Пароль должен содержать не менее 8 символов.");
    if (password != Input::password("Повторите пароль: ")) throw ValidationException("Пароли не совпадают.");
    return password;
}

void BettingSystem::registerClient() {
    const std::string name = Input::line("ФИО: ");
    if (name.empty()) throw ValidationException("ФИО не может быть пустым.");
    const std::string login = Input::line("Логин: ");
    if (login.empty() || findAccount(login)) throw ValidationException("Логин пуст или уже занят.");
    const std::string password = askNewPassword();
    accounts_.push_back(std::make_unique<Client>(nextAccountId_++, name, login, PasswordHasher::hash(password)));
    saveAll();
    std::cout << "Регистрация завершена.\n";
}

void BettingSystem::login() {
    const std::string loginName = Input::line("Логин: ");
    const std::string password = Input::password("Пароль: ");
    RegisteredUser* account = findAccount(loginName);
    if (!account || !account->active() || !account->checkPassword(password))
        throw AppException("Неверный логин или пароль, либо учётная запись заблокирована.");
    current_ = account;
    std::cout << "Добро пожаловать, " << current_->fullName() << "!\n";
}

void BettingSystem::changePassword() {
    if (!current_) throw AppException("Необходимо войти в систему.");
    if (!current_->checkPassword(Input::password("Текущий пароль: ")))
        throw AppException("Текущий пароль указан неверно.");
    const std::string hash = PasswordHasher::hash(askNewPassword());
    current_->setPasswordHash(hash);
    saveAll();
    std::cout << "Пароль успешно изменён.\n";
}

void BettingSystem::addEvent() {
    requireAdmin();
    Event e;
    e.sport = Input::line("Вид спорта: ");
    if (e.sport.empty()) throw ValidationException("Вид спорта не может быть пустым.");
    e.title = Input::line("Название события (участники): ");
    if (e.title.empty()) throw ValidationException("Название события не может быть пустым.");
    e.start = Input::line("Дата и время (ГГГГ-ММ-ДД ЧЧ:ММ): ");
    if (!DateTime::isValidEventDate(e.start))
        throw ValidationException("Дата должна иметь формат ГГГГ-ММ-ДД ЧЧ:ММ и быть календарно корректной.");
    const int count = Input::integer("Количество исходов (" + std::to_string(kMinOutcomes) + "–" +
                                     std::to_string(kMaxOutcomes) + "): ",
                                     static_cast<int>(kMinOutcomes), static_cast<int>(kMaxOutcomes));
    for (int i = 0; i < count; ++i) {
        Outcome o;
        o.name = Input::line("Название исхода: ");
        if (o.name.empty() || e.findOutcome(o.name))
            throw ValidationException("Название исхода не должно быть пустым или повторяться.");
        o.odds = Input::odds("Коэффициент (1.01–1000): ", kMinOdds, kMaxOdds);
        e.outcomes.push_back(std::move(o));
    }
    e.id = nextEventId_++;
    ensureSport(e.sport);
    events_.add(std::move(e));
    saveAll();
    std::cout << "Событие добавлено.\n";
}

void BettingSystem::editEvent() {
    requireAdmin();
    eventViewer_.showAll();
    const int id = Input::integer("ID события для редактирования: ", 1, kMaxId);
    Event* event = events_.findById(id);
    if (!event || event->status != EventStatus::Upcoming)
        throw ValidationException("Можно редактировать только предстоящие события.");
    const std::string sport = Input::line("Новый вид спорта (Enter — без изменений): ");
    const std::string title = Input::line("Новое название (Enter — без изменений): ");
    const std::string start = Input::line("Новая дата и время (ГГГГ-ММ-ДД ЧЧ:ММ, Enter — без изменений): ");
    if (!start.empty() && !DateTime::isValidEventDate(start))
        throw ValidationException("Дата должна иметь формат ГГГГ-ММ-ДД ЧЧ:ММ и быть календарно корректной.");
    if (!sport.empty()) { event->sport = sport; ensureSport(sport); }
    if (!title.empty()) event->title = title;
    if (!start.empty()) event->start = start;
    saveAll();
    std::cout << "Событие обновлено.\n";
}

void BettingSystem::editOdds() {
    requireAdmin();
    eventViewer_.showAll();
    const int id = Input::integer("ID события: ", 1, kMaxId);
    Event* event = events_.findById(id);
    if (!event || event->status != EventStatus::Upcoming)
        throw ValidationException("Коэффициенты можно менять только у предстоящих событий.");
    for (std::size_t i = 0; i < event->outcomes.size(); ++i)
        std::cout << i + 1 << ". " << event->outcomes[i].name << " (" << event->outcomes[i].odds << ")\n";
    const int choice = Input::integer("Номер исхода: ", 1, static_cast<int>(event->outcomes.size()));
    event->outcomes[static_cast<std::size_t>(choice - 1)].odds = Input::odds("Новый коэффициент (1.01–1000): ", kMinOdds, kMaxOdds);
    saveAll();
    std::cout << "Коэффициент обновлён. Уже принятые ставки сохраняют прежний коэффициент.\n";
}

void BettingSystem::deleteEvent() {
    requireAdmin();
    eventViewer_.showAll();
    const int id = Input::integer("ID события для удаления: ", 1, kMaxId);
    if (std::any_of(bets_.all().begin(), bets_.all().end(), [id](const Bet& bet) { return bet.eventId == id; }))
        throw ValidationException("Нельзя удалить событие, по которому уже зарегистрированы ставки.");
    if (!events_.findById(id)) throw ValidationException("Событие не найдено.");
    if (!Input::confirm("Удалить событие? (д/н): ")) { std::cout << "Удаление отменено.\n"; return; }
    std::erase_if(events_.all(), [id](const Event& e) { return e.id == id; });
    saveAll();
    std::cout << "Событие удалено.\n";
}

void BettingSystem::settleEvent() {
    requireAdmin();
    eventViewer_.showAll();
    const int id = Input::integer("ID завершённого события: ", 1, kMaxId);
    Event* event = events_.findById(id);
    if (!event || event->status != EventStatus::Upcoming)
        throw ValidationException("Событие не найдено или уже обработано.");
    std::cout << "Доступные исходы:\n";
    for (std::size_t i = 0; i < event->outcomes.size(); ++i)
        std::cout << i + 1 << ". " << event->outcomes[i].name << '\n';
    std::cout << "0. Событие отменено (возврат ставок)\n";
    const int choice = Input::integer("Результат: ", 0, static_cast<int>(event->outcomes.size()));
    const EventStatus newStatus = choice == 0 ? EventStatus::Cancelled : EventStatus::Finished;
    const std::string winningOutcome = choice == 0 ? "" : event->outcomes[static_cast<std::size_t>(choice - 1)].name;

    struct Settlement {
        std::size_t betIndex;
        BetStatus status;
        Kopecks payout;
    };
    std::vector<Settlement> settlements;
    for (std::size_t i = 0; i < bets_.all().size(); ++i) {
        const Bet& bet = bets_.all()[i];
        if (bet.eventId != id || bet.status != BetStatus::Pending) continue;
        BetStatus status = BetStatus::Lost;
        Kopecks payout = 0;
        if (newStatus == EventStatus::Cancelled) {
            status = BetStatus::Returned;
            payout = bet.amount;
        } else if (bet.outcome == winningOutcome) {
            status = BetStatus::Won;
            payout = payoutFor(bet.amount, bet.odds);
        }
        settlements.push_back({i, status, payout});
    }

    event->status = newStatus;
    event->winningOutcome = winningOutcome;
    const std::string paymentDate = DateTime::now();
    for (const Settlement& settlement : settlements) {
        Bet& bet = bets_.all()[settlement.betIndex];
        bet.status = settlement.status;
        bet.payout = settlement.payout;
        if (bet.status == BetStatus::Won || bet.status == BetStatus::Returned) {
            payments_.add(Payment{nextPaymentId_++, bet.id, bet.clientId, bet.payout,
                bet.status == BetStatus::Returned ? PaymentType::Refund : PaymentType::Win, paymentDate});
        }
    }
    saveAll();
    std::cout << "Результаты события рассчитаны. Обработано ставок: " << settlements.size() << ".\n";
}

void BettingSystem::manageSports() {
    requireAdmin();
    if (sports_.empty()) std::cout << "Справочник видов спорта пуст.\n";
    for (std::size_t i = 0; i < sports_.size(); ++i) {
        const auto used = std::count_if(events_.all().begin(), events_.all().end(),
                                        [&](const Event& e) { return e.sport == sports_[i]; });
        std::cout << i + 1 << ". " << sports_[i] << " (событий: " << used << ")\n";
    }
    std::cout << "1. Добавить\n2. Переименовать\n3. Удалить\n0. Назад\n";
    const int choice = Input::integer("Выбор: ", 0, 3);
    if (choice == 0) return;
    if (choice == 1) {
        const std::string name = Input::line("Название вида спорта: ");
        if (name.empty() || sportExists(name)) throw ValidationException("Название пусто или уже есть в справочнике.");
        sports_.push_back(name);
        saveAll();
        std::cout << "Вид спорта добавлен.\n";
        return;
    }
    if (sports_.empty()) throw ValidationException("Справочник видов спорта пуст.");
    const int number = Input::integer("Номер вида спорта: ", 1, static_cast<int>(sports_.size()));
    const std::string oldName = sports_[static_cast<std::size_t>(number - 1)];
    if (choice == 2) {
        const std::string name = Input::line("Новое название: ");
        if (name.empty() || sportExists(name)) throw ValidationException("Название пусто или уже есть в справочнике.");
        sports_[static_cast<std::size_t>(number - 1)] = name;
        for (auto& event : events_.all()) if (event.sport == oldName) event.sport = name;
        saveAll();
        std::cout << "Вид спорта переименован.\n";
    } else {
        if (std::any_of(events_.all().begin(), events_.all().end(), [&](const Event& e) { return e.sport == oldName; }))
            throw ValidationException("Нельзя удалить вид спорта, для которого есть события.");
        sports_.erase(sports_.begin() + (number - 1));
        saveAll();
        std::cout << "Вид спорта удалён.\n";
    }
}

void BettingSystem::placeBet() {
    requireClient();
    const auto available = events_.filter([](const Event& e) { return e.status == EventStatus::Upcoming; });
    if (available.empty()) throw ValidationException("Сейчас нет событий, доступных для ставок.");
    for (const Event& event : available) eventViewer_.print(event);
    const int eventId = Input::integer("ID события: ", 1, kMaxId);
    const Event* event = events_.findById(eventId);
    if (!event || event->status != EventStatus::Upcoming) throw ValidationException("Событие недоступно для ставок.");
    for (std::size_t i = 0; i < event->outcomes.size(); ++i)
        std::cout << i + 1 << ". " << event->outcomes[i].name << " (" << event->outcomes[i].odds << ")\n";
    const int choice = Input::integer("Выберите исход: ", 1, static_cast<int>(event->outcomes.size()));
    const Outcome& outcome = event->outcomes[static_cast<std::size_t>(choice - 1)];
    const Kopecks amount = Input::money("Сумма ставки: ", kMinStake, kMaxStake);
    const Kopecks potentialPayout = payoutFor(amount, outcome.odds);
    std::cout << "Исход: " << outcome.name << ", коэффициент " << outcome.odds
              << ", потенциальная выплата " << Text::money(potentialPayout) << '\n';
    if (!Input::confirm("Подтвердить ставку? (д/н): ")) { std::cout << "Ставка отменена.\n"; return; }
    const Bet placed{nextBetId_++, current_->id(), eventId, outcome.name, amount, outcome.odds,
                     BetStatus::Pending, 0, DateTime::now()};
    const std::string eventTitle = event->title;
    bets_.add(placed);
    saveAll();

    std::cout << "\n===== КВИТАНЦИЯ О ПРИНЯТОЙ СТАВКЕ =====\n"
              << "Ставка №" << placed.id << " от " << placed.createdAt << '\n'
              << "Клиент: " << current_->fullName() << '\n'
              << "Событие: " << eventTitle << '\n'
              << "Исход: " << placed.outcome << ", коэффициент: " << placed.odds << '\n'
              << "Сумма ставки: " << Text::money(placed.amount) << '\n'
              << "Потенциальная выплата: " << Text::money(potentialPayout) << '\n'
              << "=======================================\n"
              << "Ставка принята. Потенциальная выплата: " << Text::money(potentialPayout) << '\n';
}

void BettingSystem::manageAccounts() {
    requireAdmin();
    for (const auto& account : accounts_) account->showProfile();
    std::cout << "1. Заблокировать / разблокировать\n2. Изменить ФИО\n3. Удалить клиента\n"
                 "4. Создать администратора\n0. Назад\n";
    const int choice = Input::integer("Выбор: ", 0, 4);
    if (choice == 0) return;

    if (choice == 4) {
        const std::string name = Input::line("ФИО администратора: ");
        if (name.empty()) throw ValidationException("ФИО не может быть пустым.");
        const std::string login = Input::line("Логин: ");
        if (login.empty() || findAccount(login)) throw ValidationException("Логин пуст или уже занят.");
        const std::string password = askNewPassword();
        accounts_.push_back(std::make_unique<Administrator>(nextAccountId_++, name, login, PasswordHasher::hash(password)));
        saveAll();
        std::cout << "Администратор создан.\n";
        return;
    }

    const int id = Input::integer("ID учётной записи: ", 1, kMaxId);
    const auto it = std::find_if(accounts_.begin(), accounts_.end(), [id](const auto& a) { return a->id() == id; });
    if (it == accounts_.end()) throw ValidationException("Учётная запись не найдена.");
    RegisteredUser& account = **it;
    if (choice == 1) {
        if (&account == current_) throw ValidationException("Нельзя заблокировать собственную учётную запись.");
        account.setActive(!account.active());
        saveAll();
        std::cout << "Статус учётной записи изменён.\n";
    } else if (choice == 2) {
        account.setFullName(Input::line("Новое ФИО: "));
        saveAll();
        std::cout << "ФИО изменено.\n";
    } else {
        if (&account == current_) throw ValidationException("Нельзя удалить собственную учётную запись.");
        if (std::any_of(bets_.all().begin(), bets_.all().end(), [id](const Bet& b) { return b.clientId == id; }))
            throw ValidationException("У клиента есть ставки: удаление невозможно, заблокируйте запись.");
        if (!Input::confirm("Удалить учётную запись? (д/н): ")) { std::cout << "Удаление отменено.\n"; return; }
        accounts_.erase(it);
        saveAll();
        std::cout << "Учётная запись удалена.\n";
    }
}

void BettingSystem::clientMenu() {
    while (current_) {
        std::cout << "\n--- МЕНЮ КЛИЕНТА ---\n1. Просмотреть события\n2. Поиск событий\n"
                     "3. Сортировка и фильтрация событий\n4. Сделать ставку\n5. Мои ставки\n"
                     "6. Мои выплаты и возвраты\n7. Изменить пароль\n0. Выйти из аккаунта\n";
        const int choice = Input::integer("Выбор: ", 0, 7);
        guarded([&] {
            switch (choice) {
                case 1: eventViewer_.showAll(); break;
                case 2: eventViewer_.search(); break;
                case 3: eventViewer_.browse(); break;
                case 4: placeBet(); break;
                case 5: requireClient(); reportViewer_.showBets(false, current_->id()); break;
                case 6: requireClient(); reportViewer_.showPayments(false, current_->id()); break;
                case 7: changePassword(); break;
                case 0: current_ = nullptr; break;
                default: break;
            }
        });
    }
}

void BettingSystem::adminMenu() {
    while (current_) {
        std::cout << "\n--- МЕНЮ АДМИНИСТРАТОРА ---\n1. Просмотреть события\n2. Поиск событий\n"
                     "3. Сортировка и фильтрация событий\n4. Добавить событие\n5. Редактировать событие\n"
                     "6. Изменить коэффициенты\n7. Удалить событие\n8. Рассчитать событие\n"
                     "9. Виды спорта\n10. Все ставки\n11. Выплаты и возвраты\n12. Учётные записи\n"
                     "13. Сформировать отчёт\n14. Изменить пароль\n0. Выйти из аккаунта\n";
        const int choice = Input::integer("Выбор: ", 0, 14);
        guarded([&] {
            switch (choice) {
                case 1: eventViewer_.showAll(); break;
                case 2: eventViewer_.search(); break;
                case 3: eventViewer_.browse(); break;
                case 4: addEvent(); break;
                case 5: editEvent(); break;
                case 6: editOdds(); break;
                case 7: deleteEvent(); break;
                case 8: settleEvent(); break;
                case 9: manageSports(); break;
                case 10: requireAdmin(); reportViewer_.showBets(true, current_->id()); break;
                case 11: requireAdmin(); reportViewer_.showPayments(true, current_->id()); break;
                case 12: manageAccounts(); break;
                case 13: requireAdmin(); reportViewer_.showSummary(); break;
                case 14: changePassword(); break;
                case 0: current_ = nullptr; break;
                default: break;
            }
        });
    }
}

void BettingSystem::run() {
    try {
        while (true) {
            std::cout << "\n===== БУКМЕКЕРСКАЯ КОНТОРА =====\n1. Войти\n2. Регистрация клиента\n0. Завершить работу\n";
            const int choice = Input::integer("Выбор: ", 0, 2);
            if (choice == 0) break;
            guarded([&] {
                if (choice == 1) {
                    login();
                    if (current_->roleType() == Role::Administrator) adminMenu(); else clientMenu();
                } else {
                    registerClient();
                }
            });
        }
    } catch (const InputClosedException&) {
        std::cout << "\nВвод завершён. Работа программы остановлена.\n";
    }
    current_ = nullptr;
}

}
