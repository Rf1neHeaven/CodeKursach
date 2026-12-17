#pragma once
#include "storage.hpp"
#include "event_viewer.hpp"
#include "report_viewer.hpp"

namespace bookmaker {

class BettingSystem {
public:
    BettingSystem(const BettingSystem&) = delete;
    BettingSystem& operator=(const BettingSystem&) = delete;

    static void setDataDirectory(fs::path directory);
    static BettingSystem& instance();

    void run();

private:
    explicit BettingSystem(fs::path dataDirectory);

    FileStorage storage_;
    std::vector<std::unique_ptr<RegisteredUser>> accounts_;
    Repository<Event> events_;
    Repository<Bet> bets_;
    Repository<Payment> payments_;
    std::vector<std::string> sports_;
    EventViewer eventViewer_{events_, sports_};
    ReportViewer reportViewer_{accounts_, events_, bets_, payments_, storage_};
    RegisteredUser* current_{};
    int nextAccountId_{1}, nextEventId_{1}, nextBetId_{1}, nextPaymentId_{1};

    void load();
    void saveAll();
    void bootstrapAdministrator();

    [[nodiscard]] RegisteredUser* findAccount(const std::string& login) const;
    [[nodiscard]] Role currentRole() const;
    void requireAdmin() const;
    void requireClient() const;
    [[nodiscard]] bool sportExists(const std::string& sport) const;
    void ensureSport(const std::string& sport);

    void registerClient();
    void login();
    void changePassword();
    std::string askNewPassword() const;

    void addEvent();
    void editEvent();
    void editOdds();
    void deleteEvent();
    void settleEvent();

    void manageSports();

    void placeBet();

    void manageAccounts();

    void clientMenu();
    void adminMenu();
};

}
