#include "bookmaker/storage.hpp"

namespace bookmaker {

namespace {
const std::array<const char*, 6> kManagedFiles{
    "users.txt", "sports.txt", "events.txt", "outcomes.txt", "bets.txt", "payments.txt"};
const char* const kBackupDirectoryName = ".transaction_backup";
const char* const kManifestName = "manifest.txt";
}

FileStorage::FileStorage(fs::path directory) : directory_(std::move(directory)) {
    std::error_code ec;
    fs::create_directories(directory_, ec);
    if (ec) throw StorageException("Не удалось создать каталог данных: " + directory_.string());
    recoverInterruptedTransaction();
}

fs::path FileStorage::reportPath() const { return directory_ / "reports.txt"; }

void FileStorage::writeAtomically(const std::string& filename,
                                  const std::function<void(std::ostream&)>& writer) const {
    const fs::path target = directory_ / filename;
    const fs::path temp = directory_ / (filename + ".tmp");
    std::error_code ec;
    try {
        {
            std::ofstream out(temp, std::ios::trunc);
            if (!out) throw StorageException("Не удалось открыть файл для записи: " + target.string());
            out << std::setprecision(15);
            writer(out);
            out.flush();
            if (!out) throw StorageException("Ошибка записи файла: " + target.string());
        }
        fs::rename(temp, target, ec);
        if (ec) throw StorageException("Не удалось заменить файл " + target.string() + ": " + ec.message());
    } catch (...) {
        std::error_code ignored;
        fs::remove(temp, ignored);
        throw;
    }
}

void FileStorage::restoreFromBackup(const fs::path& backupDirectory) const {
    std::unordered_set<std::string> existed;
    {
        std::ifstream manifest(backupDirectory / kManifestName);
        if (!manifest) throw StorageException("Не найден манифест резервной копии.");
        std::string name;
        while (manifest >> std::quoted(name)) existed.insert(name);
    }
    for (const char* filename : kManagedFiles) {
        const fs::path target = directory_ / filename;
        if (existed.contains(filename)) {
            fs::copy_file(backupDirectory / filename, target, fs::copy_options::overwrite_existing);
        } else {
            std::error_code ec;
            fs::remove(target, ec);
            if (ec) throw StorageException("Не удалось удалить файл при откате: " + target.string());
        }
        std::error_code ignored;
        fs::remove(directory_ / (std::string(filename) + ".tmp"), ignored);
    }
}

void FileStorage::recoverInterruptedTransaction() const {
    const fs::path backup = directory_ / kBackupDirectoryName;
    std::error_code ec;
    if (!fs::exists(backup, ec)) return;
    if (fs::exists(backup / kManifestName, ec)) {
        try {
            restoreFromBackup(backup);
        } catch (const std::exception& e) {
            throw StorageException(std::string("Не удалось восстановить данные после прерванного сохранения: ") + e.what());
        }
    }
    fs::remove_all(backup, ec);
}

void FileStorage::transaction(const std::function<void()>& operation) const {
    const fs::path backup = directory_ / kBackupDirectoryName;
    std::error_code ec;
    fs::remove_all(backup, ec);
    ec.clear();

    try {
        fs::create_directories(backup);
        std::vector<std::string> existed;
        for (const char* filename : kManagedFiles) {
            const fs::path source = directory_ / filename;
            if (fs::exists(source)) {
                fs::copy_file(source, backup / filename, fs::copy_options::overwrite_existing);
                existed.emplace_back(filename);
            }
        }
        std::ofstream manifest(backup / kManifestName, std::ios::trunc);
        for (const auto& name : existed) manifest << std::quoted(name) << '\n';
        manifest.flush();
        if (!manifest) throw StorageException("Не удалось записать манифест резервной копии.");
    } catch (...) {
        fs::remove_all(backup, ec);
        throw StorageException("Не удалось создать резервную копию файлов перед сохранением.");
    }

    try {
        operation();
        fs::remove(backup / kManifestName);
    } catch (...) {
        const std::exception_ptr original = std::current_exception();
        try {
            restoreFromBackup(backup);
            fs::remove_all(backup);
        } catch (...) {
            throw StorageException(
                "Ошибка сохранения и восстановления данных. Резервная копия находится в каталоге " +
                backup.string() + "; при следующем запуске будет выполнена повторная попытка восстановления.");
        }
        std::rethrow_exception(original);
    }
    fs::remove_all(backup, ec);
}

void FileStorage::saveAccounts(const std::vector<std::unique_ptr<RegisteredUser>>& accounts) const {
    writeAtomically("users.txt", [&](std::ostream& out) {
        for (const auto& account : accounts) {
            const char type = account->roleType() == Role::Administrator ? 'A' : 'C';
            out << type << ' ' << account->id() << ' ' << std::quoted(account->fullName()) << ' '
                << std::quoted(account->login()) << ' ' << std::quoted(account->passwordHash()) << ' '
                << account->active() << '\n';
        }
    });
}

void FileStorage::loadAccounts(std::vector<std::unique_ptr<RegisteredUser>>& accounts) const {
    std::ifstream in(directory_ / "users.txt");
    if (!in) return;
    char type{}; int id{}; bool active{}; std::string name, login, hash;
    while (in >> type >> id >> std::quoted(name) >> std::quoted(login) >> std::quoted(hash) >> active) {
        try {
            if (type == 'A') accounts.push_back(std::make_unique<Administrator>(id, name, login, hash, active));
            else if (type == 'C') accounts.push_back(std::make_unique<Client>(id, name, login, hash, active));
            else throw StorageException("Неизвестный тип учётной записи в users.txt.");
        } catch (const ValidationException& e) {
            throw StorageException(std::string("Некорректная запись в users.txt: ") + e.what());
        }
    }
    if (!in.eof()) throw StorageException("Файл users.txt повреждён.");
}

void FileStorage::saveSports(const std::vector<std::string>& sports) const {
    save("sports.txt", sports, [](std::ostream& out, const std::string& sport) {
        out << std::quoted(sport) << '\n';
    });
}

void FileStorage::loadSports(std::vector<std::string>& sports) const {
    std::ifstream in(directory_ / "sports.txt");
    if (!in) return;
    std::string sport;
    while (in >> std::quoted(sport)) sports.push_back(std::move(sport));
    if (!in.eof()) throw StorageException("Файл sports.txt повреждён.");
}

void FileStorage::saveEvents(const Repository<Event>& events) const {
    save("events.txt", events.all(), [](std::ostream& out, const Event& event) { out << event << '\n'; });
}

void FileStorage::loadEvents(Repository<Event>& events) const {
    std::ifstream in(directory_ / "events.txt");
    if (!in) return;
    Event event;
    while (in >> event) events.add(std::move(event));
    if (!in.eof()) throw StorageException("Файл events.txt повреждён.");
}

void FileStorage::saveOutcomes(const Repository<Event>& events) const {
    writeAtomically("outcomes.txt", [&](std::ostream& out) {
        for (const auto& event : events.all())
            for (const auto& outcome : event.outcomes) out << event.id << ' ' << outcome << '\n';
    });
}

void FileStorage::loadOutcomes(Repository<Event>& events) const {
    std::ifstream in(directory_ / "outcomes.txt");
    if (!in) return;
    int eventId{};
    Outcome outcome;
    while (in >> eventId >> outcome) {
        Event* event = events.findById(eventId);
        if (!event || outcome.name.empty() || !std::isfinite(outcome.odds) || outcome.odds <= 0.0)
            throw StorageException("Некорректная запись в outcomes.txt.");
        event->outcomes.push_back(std::move(outcome));
    }
    if (!in.eof()) throw StorageException("Файл outcomes.txt повреждён.");
}

void FileStorage::saveBets(const Repository<Bet>& bets) const {
    save("bets.txt", bets.all(), [](std::ostream& out, const Bet& bet) { out << bet << '\n'; });
}

void FileStorage::loadBets(Repository<Bet>& bets) const {
    std::ifstream in(directory_ / "bets.txt");
    if (!in) return;
    Bet bet;
    while (in >> bet) bets.add(std::move(bet));
    if (!in.eof()) throw StorageException("Файл bets.txt повреждён.");
}

void FileStorage::savePayments(const Repository<Payment>& payments) const {
    save("payments.txt", payments.all(), [](std::ostream& out, const Payment& payment) { out << payment << '\n'; });
}

void FileStorage::loadPayments(Repository<Payment>& payments) const {
    std::ifstream in(directory_ / "payments.txt");
    if (!in) return;
    Payment payment;
    while (in >> payment) payments.add(std::move(payment));
    if (!in.eof()) throw StorageException("Файл payments.txt повреждён.");
}

}
