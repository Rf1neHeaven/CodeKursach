#include "bookmaker/data_validator.hpp"

namespace bookmaker {

void DataValidator::validate() const {
    const auto fail = [](const char* message) { throw StorageException(message); };

    std::unordered_set<std::string> sportNames;
    for (const auto& sport : sports_)
        if (sport.empty() || !sportNames.insert(sport).second)
            fail("Повторяющийся или пустой вид спорта в sports.txt.");

    std::unordered_map<int, const RegisteredUser*> accountById;
    std::unordered_set<std::string> logins;
    for (const auto& account : accounts_) {
        if (account->id() <= 0 || !accountById.emplace(account->id(), account.get()).second ||
            account->login().empty() || !logins.insert(account->login()).second)
            fail("Нарушена целостность учётных записей в users.txt.");
    }

    std::unordered_map<int, const Event*> eventById;
    for (const auto& event : events_.all()) {
        if (event.id <= 0 || !eventById.emplace(event.id, &event).second || event.sport.empty() ||
            !sportNames.contains(event.sport) || event.title.empty() ||
            !DateTime::isValidEventDate(event.start) ||
            event.outcomes.size() < kMinOutcomes || event.outcomes.size() > kMaxOutcomes)
            fail("Нарушена целостность спортивных событий в events.txt.");
        std::unordered_set<std::string> outcomeNames;
        for (const auto& outcome : event.outcomes) {
            if (outcome.name.empty() || !outcomeNames.insert(outcome.name).second ||
                !std::isfinite(outcome.odds) || outcome.odds <= 0.0 || outcome.odds > kMaxOdds)
                fail("Некорректный исход или коэффициент в outcomes.txt.");
        }
        if ((event.status == EventStatus::Finished && !outcomeNames.contains(event.winningOutcome)) ||
            (event.status != EventStatus::Finished && !event.winningOutcome.empty()))
            fail("Результат спортивного события не соответствует его статусу.");
    }

    std::unordered_map<int, const Bet*> betById;
    for (const auto& bet : bets_.all()) {
        const auto eventIt = eventById.find(bet.eventId);
        const Event* event = eventIt == eventById.end() ? nullptr : eventIt->second;
        const auto accountIt = accountById.find(bet.clientId);
        const bool oddsOk = std::isfinite(bet.odds) && bet.odds > 0.0 && bet.odds <= kMaxOdds;
        const Kopecks expectedPayout = !oddsOk ? 0
                                     : bet.status == BetStatus::Won ? payoutFor(bet.amount, bet.odds)
                                     : bet.status == BetStatus::Returned ? bet.amount : 0;
        const bool statusMatchesEvent = event &&
            ((bet.status == BetStatus::Pending && event->status == EventStatus::Upcoming) ||
             ((bet.status == BetStatus::Won || bet.status == BetStatus::Lost) && event->status == EventStatus::Finished) ||
             (bet.status == BetStatus::Returned && event->status == EventStatus::Cancelled));
        const bool statusMatchesResult = event &&
            (bet.status == BetStatus::Won ? bet.outcome == event->winningOutcome
           : bet.status == BetStatus::Lost ? bet.outcome != event->winningOutcome : true);
        if (bet.id <= 0 || !betById.emplace(bet.id, &bet).second ||
            accountIt == accountById.end() || accountIt->second->roleType() != Role::Client ||
            !event || !event->findOutcome(bet.outcome) ||
            bet.amount < kMinStake || bet.amount > kMaxStake || !oddsOk || bet.payout < 0 ||
            !statusMatchesEvent || !statusMatchesResult || bet.payout != expectedPayout)
            fail("Нарушена целостность ставки в bets.txt.");
    }

    std::unordered_map<int, int> paymentsPerBet;
    std::unordered_set<int> paymentIds;
    for (const auto& payment : payments_.all()) {
        const auto betIt = betById.find(payment.betId);
        if (payment.id <= 0 || !paymentIds.insert(payment.id).second || betIt == betById.end() ||
            payment.amount <= 0)
            fail("Нарушена целостность финансовой операции в payments.txt.");
        const Bet& bet = *betIt->second;
        if (bet.clientId != payment.clientId || bet.payout != payment.amount ||
            (payment.type == PaymentType::Win && bet.status != BetStatus::Won) ||
            (payment.type == PaymentType::Refund && bet.status != BetStatus::Returned))
            fail("Финансовая операция не соответствует ставке.");
        ++paymentsPerBet[payment.betId];
    }
    for (const auto& bet : bets_.all()) {
        const int count = paymentsPerBet.contains(bet.id) ? paymentsPerBet[bet.id] : 0;
        const bool requiresPayment = bet.status == BetStatus::Won || bet.status == BetStatus::Returned;
        if (count != (requiresPayment ? 1 : 0))
            fail("Количество финансовых операций не соответствует статусу ставки.");
    }
}

} // namespace bookmaker
