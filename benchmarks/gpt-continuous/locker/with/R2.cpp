#include "locker.hpp"
#include <algorithm>
#include <tuple>
#include <utility>

namespace locker {
namespace {
constexpr int deadline = 250;
constexpr int waitMs = 100;

std::vector<Cell> candidates(Size parcel, const std::vector<Cell>& cells) {
    std::vector<Cell> choices;
    for (const auto& cell : cells) {
        if (parcel == Size::S && cell.size == Size::L) continue;
        if (cell.vacant && cell.online && !cell.reserved && cell.size >= parcel)
            choices.push_back(cell);
    }
    std::sort(choices.begin(), choices.end(), [](const Cell& a, const Cell& b) {
        return std::tie(a.size, a.id) < std::tie(b.size, b.id);
    });
    // Rejections consume L cells in ascending order, leaving the largest id in reserve.
    if (parcel == Size::M && !choices.empty() && choices.back().size == Size::L)
        choices.pop_back();
    return choices;
}

class Controller {
    std::vector<Event> events;
    std::size_t next = 0;
    int now = 0;
    std::vector<Send> sends;

public:
    explicit Controller(const std::vector<Event>& input) : events(input) {
        std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
            return a.at_ms < b.at_ms;
        });
    }

    bool atDeadline() const { return now == deadline; }

    const Event* sendAndWait(int request, int cell) {
        sends.push_back({now, request, cell});
        const int until = std::min(deadline, now + waitMs);
        while (next < events.size() && events[next].at_ms <= until) {
            const auto& event = events[next++];
            if (event.request_id != request || event.cell_id != cell) continue;
            now = event.at_ms;
            return &event;
        }
        now = until;
        return nullptr;
    }

    Result finish(Status status, int cell = 0) {
        return {status, cell, now, std::move(sends)};
    }
};
}

Result dispatch(Size parcel, const std::vector<Cell>& cells,
                const std::vector<Event>& events) {
    Controller controller(events);
    const auto choices = candidates(parcel, cells);
    if (choices.empty()) return controller.finish(Status::NoAvailable);

    int request = 0;
    for (const auto& cell : choices) {
        if (controller.atDeadline()) return controller.finish(Status::Deadline);
        ++request;
        auto reply = controller.sendAndWait(request, cell.id);
        if (!reply && !controller.atDeadline())
            reply = controller.sendAndWait(request, cell.id);
        if (!reply) return controller.finish(Status::Unknown, cell.id);
        if (reply->ack == Ack::Opened) return controller.finish(Status::Opened, cell.id);
        // Only an explicit rejection makes switching cells safe.
    }
    return controller.finish(Status::AllRejected);
}
}
