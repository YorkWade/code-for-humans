#include "locker.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <tuple>
#include <utility>

namespace locker {
namespace {
constexpr int wait_ms = 100;
constexpr int deadline_ms = 250;

std::vector<Cell> candidates_for(Size parcel, const std::vector<Cell>& cells) {
    std::vector<Cell> candidates;
    for (const Cell& cell : cells) {
        if (parcel == Size::S && cell.size == Size::L) continue;
        if (cell.vacant && cell.online && !cell.reserved && cell.size >= parcel) {
            candidates.push_back(cell);
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](const Cell& a, const Cell& b) {
        return std::tie(a.size, a.id) < std::tie(b.size, b.id);
    });
    // Rejections advance in order, so the highest-numbered L is always the last one left.
    if (parcel == Size::M && !candidates.empty() && candidates.back().size == Size::L) {
        candidates.pop_back();
    }
    return candidates;
}

struct Session {
    const std::vector<Event>& events;
    std::size_t next_event = 0;
    int now = 0;
    std::vector<Send> sends{};

    std::optional<Ack> send_and_wait(int request_id, int cell_id) {
        sends.push_back({now, request_id, cell_id});
        const int until = std::min(now + wait_ms, deadline_ms);
        while (next_event < events.size() && events[next_event].at_ms <= until) {
            const Event& event = events[next_event++];
            if (event.request_id == request_id && event.cell_id == cell_id) {
                now = event.at_ms;
                return event.ack;
            }
        }
        now = until;
        return std::nullopt;
    }

    Result finish(Status status, int cell_id = 0) {
        return {status, cell_id, now, std::move(sends)};
    }
};
} // namespace

Result dispatch(Size parcel, const std::vector<Cell>& cells,
                const std::vector<Event>& events) {
    auto ordered = events;
    std::stable_sort(ordered.begin(), ordered.end(), [](const Event& a, const Event& b) {
        return a.at_ms < b.at_ms;
    });
    Session session{ordered};
    const auto candidates = candidates_for(parcel, cells);
    if (candidates.empty()) {
        return session.finish(Status::NoAvailable);
    }

    int request_id = 0;
    for (const Cell& cell : candidates) {
        if (session.now >= deadline_ms) {
            return session.finish(Status::Deadline);
        }

        ++request_id;
        auto ack = session.send_and_wait(request_id, cell.id);
        if (!ack && session.now < deadline_ms) {
            ack = session.send_and_wait(request_id, cell.id);
        }

        if (ack == Ack::Opened) {
            return session.finish(Status::Opened, cell.id);
        }
        if (!ack) {
            return session.finish(Status::Unknown, cell.id);
        }
        // Only a confirmed rejection makes it safe to try another door.
    }
    return session.finish(Status::AllRejected);
}
} // namespace locker
