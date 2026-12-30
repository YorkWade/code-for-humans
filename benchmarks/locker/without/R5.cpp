#include "locker.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <tuple>
#include <utility>

namespace locker {
namespace {
constexpr int standard_wait_ms = 100;
constexpr int large_wait_ms = 60;
constexpr int pending_wait_ms = 70;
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

struct WaitWindow {
    int until;
    bool pending = false;
};

const Event* take_final_reply(const std::vector<Event>& events, std::size_t& next,
                              const Send& request, WaitWindow& window) {
    while (next < events.size() && events[next].at_ms <= window.until) {
        const Event& event = events[next++];
        if (event.request_id != request.request_id || event.cell_id != request.cell_id) {
            continue;
        }
        if (event.ack != Ack::Pending) {
            return &event;
        }
        if (!window.pending) {
            window.pending = true;
            window.until = std::clamp(event.at_ms + pending_wait_ms, window.until, deadline_ms);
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
    // Candidates of each size are contiguous, so only the latest jam matters.
    std::optional<Size> jammed_size;
    for (const Cell& cell : candidates) {
        if (cell.size == jammed_size) {
            continue;
        }
        if (now == deadline_ms) {
            return {Status::Deadline, 0, now, std::move(sends)};
        }

        ++request_id;
        const int wait_ms = cell.size == Size::L ? large_wait_ms : standard_wait_ms;
        for (int attempt = 1; ; ++attempt) {
            sends.push_back({now, request_id, cell.id});
            WaitWindow window{std::min(now + wait_ms, deadline_ms)};
            const Event* reply = take_final_reply(ordered_events, next, sends.back(), window);
            if (reply) {
                now = reply->at_ms;
                if (reply->ack == Ack::Opened) {
                    return {Status::Opened, cell.id, now, std::move(sends)};
                }
                if (reply->ack == Ack::Jammed) {
                    jammed_size = cell.size;
                }
                break;
            }

            now = window.until;
            if (window.pending || attempt == 2 || now == deadline_ms) {
                return {Status::Unknown, cell.id, now, std::move(sends)};
            }
        }
    }
    return {Status::AllRejected, 0, now, std::move(sends)};
}
} // namespace locker
