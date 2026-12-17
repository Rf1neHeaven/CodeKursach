#pragma once
#include "repository.hpp"

namespace bookmaker {

class EventViewer {
public:
    EventViewer(const Repository<Event>& events, const std::vector<std::string>& sports)
        : events_(events), sports_(sports) {}

    void print(const Event& event) const;
    void showAll() const;
    void search() const;
    void browse() const;

private:
    const Repository<Event>& events_;
    const std::vector<std::string>& sports_;
};

} // namespace bookmaker
