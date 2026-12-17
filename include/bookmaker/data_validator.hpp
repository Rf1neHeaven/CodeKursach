#pragma once
#include "repository.hpp"
#include "datetime.hpp"

namespace bookmaker {

class DataValidator {
public:
    DataValidator(const std::vector<std::unique_ptr<RegisteredUser>>& accounts,
                  const std::vector<std::string>& sports,
                  const Repository<Event>& events,
                  const Repository<Bet>& bets,
                  const Repository<Payment>& payments)
        : accounts_(accounts), sports_(sports), events_(events), bets_(bets), payments_(payments) {}

    void validate() const;

private:
    const std::vector<std::unique_ptr<RegisteredUser>>& accounts_;
    const std::vector<std::string>& sports_;
    const Repository<Event>& events_;
    const Repository<Bet>& bets_;
    const Repository<Payment>& payments_;
};

} // namespace bookmaker
