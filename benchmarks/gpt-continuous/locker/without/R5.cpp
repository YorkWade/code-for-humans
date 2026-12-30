#include "locker.hpp"
#include <algorithm>
#include <tuple>
#include <optional>

namespace locker {
Result dispatch(Size parcel, const std::vector<Cell>& cells,
                const std::vector<Event>& events) {
    std::vector<Cell> candidates;
    for (const Cell& c : cells)
        if (c.vacant && c.online && !c.reserved && c.size >= parcel &&
            !(parcel == Size::S && c.size == Size::L))
            candidates.push_back(c);
    std::sort(candidates.begin(), candidates.end(), [](const Cell& a, const Cell& b) {
        return std::tie(a.size, a.id) < std::tie(b.size, b.id);
    });
    // With a fixed candidate set, the highest numbered L always stays in reserve.
    if (parcel == Size::M && !candidates.empty() && candidates.back().size == Size::L)
        candidates.pop_back();
    if (candidates.empty()) return {Status::NoAvailable, 0, 0, {}};

    constexpr int deadline = 250;
    std::vector<Send> sends;
    auto ordered = events;
    std::stable_sort(ordered.begin(), ordered.end(), [](const Event& a, const Event& b) {
        return a.at_ms < b.at_ms;
    });
    auto next = ordered.begin();
    int time = 0, request = 0;
    // Sizes are contiguous in the sorted list, so we never revisit a previous group.
    std::optional<Size> jammed;
    for (const Cell& c : candidates) {
        if (jammed == c.size) continue;
        if (time >= deadline) return {Status::Deadline, 0, deadline, sends};
        ++request;
        const int window = c.size == Size::L ? 60 : 100;
        bool rejected = false, pending = false;
        for (int attempt = 1; attempt <= 2; ++attempt) {
            sends.push_back({time, request, c.id});
            int until = std::min(time + window, deadline);
            while (next != ordered.end() && next->at_ms <= until) {
                const Event& e = *next++;
                if (e.request_id != request || e.cell_id != c.id) continue;
                if (e.ack == Ack::Pending) {
                    if (!pending)
                        until = std::min(deadline, std::max(until, e.at_ms + 70));
                    pending = true;
                    continue;
                }
                time = e.at_ms;
                if (e.ack == Ack::Opened) return {Status::Opened, c.id, time, sends};
                if (e.ack == Ack::Jammed) jammed = c.size;
                rejected = true;
                break;
            }
            if (rejected) break;
            time = until;
            if (pending || attempt == 2 || time == deadline)
                return {Status::Unknown, c.id, time, sends};
        }
    }
    return {Status::AllRejected, 0, time, sends};
}
}
