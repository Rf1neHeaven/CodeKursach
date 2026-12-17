#pragma once
#include "repository.hpp"
#include "datetime.hpp"

namespace bookmaker {

class FileStorage {
public:

    explicit FileStorage(fs::path directory = "data");

    [[nodiscard]] const fs::path& directory() const noexcept { return directory_; }
    [[nodiscard]] fs::path reportPath() const;

    void transaction(const std::function<void()>& operation) const;

    void saveAccounts(const std::vector<std::unique_ptr<RegisteredUser>>& accounts) const;
    void loadAccounts(std::vector<std::unique_ptr<RegisteredUser>>& accounts) const;
    void saveSports(const std::vector<std::string>& sports) const;
    void loadSports(std::vector<std::string>& sports) const;
    void saveEvents(const Repository<Event>& events) const;
    void loadEvents(Repository<Event>& events) const;
    void saveOutcomes(const Repository<Event>& events) const;
    void loadOutcomes(Repository<Event>& events) const;
    void saveBets(const Repository<Bet>& bets) const;
    void loadBets(Repository<Bet>& bets) const;
    void savePayments(const Repository<Payment>& payments) const;
    void loadPayments(Repository<Payment>& payments) const;

private:
    fs::path directory_;

    void writeAtomically(const std::string& filename,
                         const std::function<void(std::ostream&)>& writer) const;
    void restoreFromBackup(const fs::path& backupDirectory) const;
    void recoverInterruptedTransaction() const;

    template<class T, class RecordWriter>
    void save(const std::string& filename, const std::vector<T>& values, RecordWriter record) const {
        writeAtomically(filename, [&](std::ostream& out) {
            for (const auto& value : values) record(out, value);
        });
    }
};

}
