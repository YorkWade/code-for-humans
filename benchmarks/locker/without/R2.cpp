#include "locker.hpp"

#include <algorithm>
#include <cstddef>
#include <tuple>
#include <utility>

namespace locker {
namespace {
constexpr int wait_ms = 100;
constexpr int deadline_ms = 250;

std::vector<Cell> select_cells(Size parcel, const std::vector<Cell>& cells) {
    std::vector<Cell> candidates;
    for (const Cell& cell : cells) {
        if (parcel == Size::S && cell.size == Size::L) {
            continue;
        }
        if (cell.vacant && cell.online && !cell.reserved && cell.size >= parcel) {
            candidates.push_back(cell);
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](const Cell& a, const Cell& b) {
        return std::tie(a.size, a.id) < std::tie(b.size, b.id);
    });
    // Rejections consume candidates in order, so the last L is always the one to keep.
    if (parcel == Size::M && !candidates.empty() && candidates.back().size == Size::L) {
        candidates.pop_back();
    }
    return candidates;
}

const Event* take_reply(const std::vector<Event>& events, std::size_t& next,
                        const Send& request, int until) {
    while (next < events.size() && events[next].at_ms <= until) {
        const Event& event = events[next++];
        if (event.request_id == request.request_id && event.cell_id == request.cell_id) {
            return &event;
        }
    }
    return nullptr;
}
} // namespace

Result dispatch(Size parcel, const std::vector<Cell>& cells,
                const std::vector<Event>& events) {
    const auto candidates = select_cells(parcel, cells);
    if (candidates.empty()) {
        return {Status::NoAvailable, 0, 0, {}};
    }

    auto ordered_events = events;
    std::stable_sort(ordered_events.begin(), ordered_events.end(), [](const Event& a, const Event& b) {
        return a.at_ms < b.at_ms;
    });

    std::vector<Send> sends;
    std::size_t next = 0;
    int now = 0;
    int request_id = 0;
    for (const Cell& cell : candidates) {
        if (now == deadline_ms) {
            return {Status::Deadline, 0, now, std::move(sends)};
        }

        ++request_id;
        for (int attempt = 1; ; ++attempt) {
            sends.push_back({now, request_id, cell.id});
            const int until = std::min(now + wait_ms, deadline_ms);
            const Event* reply = take_reply(ordered_events, next, sends.back(), until);
            if (reply) {
                now = reply->at_ms;
                if (reply->ack == Ack::Opened) {
                    return {Status::Opened, cell.id, now, std::move(sends)};
                }
                // Only a confirmed rejection permits trying a different door.
                break;
            }

            now = until;
            if (attempt == 2 || now == deadline_ms) {
                return {Status::Unknown, cell.id, now, std::move(sends)};
            }
        }
    }
    return {Status::AllRejected, 0, now, std::move(sends)};
}
} // namespace locker
