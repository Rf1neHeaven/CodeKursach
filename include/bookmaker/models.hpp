#pragma once
#include "support.hpp"

namespace bookmaker {

inline constexpr std::size_t kMinOutcomes = 2;
inline constexpr std::size_t kMaxOutcomes = 10;
inline constexpr double kMinOdds = 1.01;
inline constexpr double kMaxOdds = 1000.0;
inline constexpr Kopecks kMinStake = 1;
inline constexpr Kopecks kMaxStake = 100'000'000'000;

[[nodiscard]] Kopecks payoutFor(Kopecks stake, double odds);

enum class Role { Client, Administrator };
enum class EventStatus { Upcoming, Finished, Cancelled };
enum class BetStatus { Pending, Won, Lost, Returned };
enum class PaymentType { Win, Refund };

class Person {
    static std::size_t liveCount_;
protected:
    int id_{};
    std::string fullName_;
public:
    Person(int id, std::string fullName);
    virtual ~Person();
    [[nodiscard]] static std::size_t liveCount() noexcept;
    [[nodiscard]] int id() const noexcept;
    [[nodiscard]] const std::string& fullName() const noexcept;
    void setFullName(std::string value);
    [[nodiscard]] virtual std::string role() const = 0;
    virtual void showProfile() const = 0;
};

class Account : public Person {
    std::string login_;
    std::unique_ptr<std::string> passwordHash_;
    bool active_{true};
public:
    Account(int id, std::string fullName, std::string login, std::string passwordHash, bool active = true);
    [[nodiscard]] const std::string& login() const noexcept;
    [[nodiscard]] const std::string& passwordHash() const noexcept;
    void setPasswordHash(std::string hash);
    [[nodiscard]] bool active() const noexcept;
    void setActive(bool value) noexcept;
    [[nodiscard]] bool checkPassword(std::string_view password) const;
    void showProfile() const override;
    ~Account() override;
};

class RegisteredUser : public Account {
public:
    using Account::Account;
    [[nodiscard]] virtual Role roleType() const noexcept = 0;
    [[nodiscard]] virtual bool canPlaceBets() const noexcept = 0;
};

class Client final : public RegisteredUser {
public:
    Client(int id, std::string fullName, std::string login, std::string passwordHash, bool active = true);
    [[nodiscard]] std::string role() const override;
    [[nodiscard]] Role roleType() const noexcept override;
    [[nodiscard]] bool canPlaceBets() const noexcept override;
};

class Administrator final : public RegisteredUser {
public:
    Administrator(int id, std::string fullName, std::string login, std::string passwordHash, bool active = true);
    [[nodiscard]] std::string role() const override;
    [[nodiscard]] Role roleType() const noexcept override;
    [[nodiscard]] bool canPlaceBets() const noexcept override;
};

struct Outcome {
    std::string name;
    double odds{};
    friend std::ostream& operator<<(std::ostream& out, const Outcome& value) {
        return out << std::quoted(value.name) << ' ' << value.odds;
    }
    friend std::istream& operator>>(std::istream& in, Outcome& value) {
        return in >> std::quoted(value.name) >> value.odds;
    }
};

struct Event {
    int id{};
    std::string sport;
    std::string title;
    std::string start;
    std::vector<Outcome> outcomes;
    EventStatus status{EventStatus::Upcoming};
    std::string winningOutcome;

    [[nodiscard]] const Outcome* findOutcome(const std::string& name) const;
    [[nodiscard]] double maxOdds() const noexcept;
    friend std::ostream& operator<<(std::ostream& out, const Event& value);
    friend std::istream& operator>>(std::istream& in, Event& value);
};

struct Bet {
    int id{};
    int clientId{};
    int eventId{};
    std::string outcome;
    Kopecks amount{};
    double odds{};
    BetStatus status{BetStatus::Pending};
    Kopecks payout{};
    std::string createdAt;
    friend std::ostream& operator<<(std::ostream& out, const Bet& value);
    friend std::istream& operator>>(std::istream& in, Bet& value);
};

struct Payment {
    int id{};
    int betId{};
    int clientId{};
    Kopecks amount{};
    PaymentType type{PaymentType::Win};
    std::string date;
    friend std::ostream& operator<<(std::ostream& out, const Payment& value);
    friend std::istream& operator>>(std::istream& in, Payment& value);
};

class Report {
    std::string from_, to_, generatedAt_;
    std::size_t total_{}, won_{}, lost_{}, pending_{}, returned_{};
    Kopecks accepted_{}, winnings_{}, refunds_{}, houseResult_{};
public:
    Report(std::string from, std::string to, std::string generatedAt);
    [[nodiscard]] bool covers(const Bet& bet) const;
    void add(const Bet& bet);
    [[nodiscard]] std::size_t total() const noexcept { return total_; }
    [[nodiscard]] std::size_t won() const noexcept { return won_; }
    [[nodiscard]] std::size_t lost() const noexcept { return lost_; }
    [[nodiscard]] std::size_t pending() const noexcept { return pending_; }
    [[nodiscard]] std::size_t returned() const noexcept { return returned_; }
    [[nodiscard]] Kopecks accepted() const noexcept { return accepted_; }
    [[nodiscard]] Kopecks winnings() const noexcept { return winnings_; }
    [[nodiscard]] Kopecks refunds() const noexcept { return refunds_; }
    [[nodiscard]] Kopecks houseResult() const noexcept { return houseResult_; }
    friend std::ostream& operator<<(std::ostream& out, const Report& report);
};

}
