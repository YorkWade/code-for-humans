#include "locker.hpp"
#include <algorithm>
#include <tuple>
#include <utility>

namespace locker {
namespace {
constexpr int deadline = 250;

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

enum class Outcome { Opened, Rejected, Jammed, Timeout, PendingTimeout };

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

    Outcome sendAndWait(int request, const Cell& cell) {
        sends.push_back({now, request, cell.id});
        const int waitMs = cell.size == Size::L ? 60 : 100;
        int until = std::min(deadline, now + waitMs);
        bool pending = false;
        while (next < events.size() && events[next].at_ms <= until) {
            const auto& event = events[next++];
            if (event.request_id != request || event.cell_id != cell.id) continue;
            if (event.ack == Ack::Pending) {
                if (!pending)
                    until = std::min(deadline, std::max(until, event.at_ms + 70));
                pending = true;
                continue;
            }
            now = event.at_ms;
            if (event.ack == Ack::Jammed) return Outcome::Jammed;
            return event.ack == Ack::Opened ? Outcome::Opened : Outcome::Rejected;
        }
        now = until;
        return pending ? Outcome::PendingTimeout : Outcome::Timeout;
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
    auto next = choices.begin();
    while (next != choices.end()) {
        const auto& cell = *next++;
        if (controller.atDeadline()) return controller.finish(Status::Deadline);
        ++request;
        auto reply = controller.sendAndWait(request, cell);
        if (reply == Outcome::Timeout && !controller.atDeadline())
            reply = controller.sendAndWait(request, cell);
        if (reply == Outcome::Opened) return controller.finish(Status::Opened, cell.id);
        if (reply == Outcome::Rejected) continue;
        if (reply != Outcome::Jammed) return controller.finish(Status::Unknown, cell.id);

        // Equal sizes are contiguous in candidate order.
        while (next != choices.end() && next->size == cell.size) ++next;
    }
    return controller.finish(Status::AllRejected);
}
}
