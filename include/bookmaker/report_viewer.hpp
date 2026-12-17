#pragma once
#include "storage.hpp"

namespace bookmaker {

class ReportViewer {
public:
    ReportViewer(const std::vector<std::unique_ptr<RegisteredUser>>& accounts,
                 const Repository<Event>& events,
                 const Repository<Bet>& bets,
                 const Repository<Payment>& payments,
                 const FileStorage& storage)
        : accounts_(accounts), events_(events), bets_(bets), payments_(payments), storage_(storage) {}

    void showBets(bool allClients, int clientId) const;
    void showPayments(bool allClients, int clientId) const;
    void showSummary() const;

private:
    const std::vector<std::unique_ptr<RegisteredUser>>& accounts_;
    const Repository<Event>& events_;
    const Repository<Bet>& bets_;
    const Repository<Payment>& payments_;
    const FileStorage& storage_;

    [[nodiscard]] const RegisteredUser* findAccountById(int id) const;
};

} // namespace bookmaker
