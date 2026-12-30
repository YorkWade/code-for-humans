#include "locker.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace locker {

Result dispatch(Size parcel, const std::vector<Cell>& cells,
                const std::vector<Event>& events) {
    struct Candidate {
        int id;
        int size;
    };

    std::vector<Candidate> candidates;
    const int parcelSize = static_cast<int>(parcel);
    const auto waitDurationFor = [](int cellSize) {
        return cellSize == static_cast<int>(Size::L) ? 60 : 100;
    };
    for (const Cell& cell : cells) {
        const int cellSize = static_cast<int>(cell.size);
        bool sizeAllowed = cellSize >= parcelSize;
        if (parcelSize == static_cast<int>(Size::S)) {
            sizeAllowed = cellSize == static_cast<int>(Size::S) ||
                          cellSize == static_cast<int>(Size::M);
        }
        if (cell.vacant && cell.online && !cell.reserved && sizeAllowed) {
            candidates.push_back(Candidate{cell.id, cellSize});
        }
    }

    std::sort(candidates.begin(), candidates.end(),
              [](const Candidate& a, const Candidate& b) {
                  if (a.size != b.size) {
                      return a.size < b.size;
                  }
                  return a.id < b.id;
              });

    const auto hasSelectable = [&](std::size_t index) {
        if (index >= candidates.size()) {
            return false;
        }
        if (parcelSize == static_cast<int>(Size::M) &&
            candidates[index].size == static_cast<int>(Size::L)) {
            return candidates.size() - index >= 2;
        }
        return true;
    };

    Result result;
    result.status = Status::NoAvailable;
    result.cell_id = 0;
    result.end_ms = 0;

    if (!hasSelectable(0)) {
        return result;
    }

    std::size_t candidateIndex = 0;
    int requestId = 1;
    int currentCell = candidates.front().id;
    int waitDeadline = waitDurationFor(candidates.front().size);
    bool retried = false;
    bool pending = false;
    int pendingAt = 0;
    bool blockedSize[3] = {false, false, false};
    const auto skipBlocked = [&](std::size_t index) {
        while (index < candidates.size() &&
               blockedSize[candidates[index].size]) {
            ++index;
        }
        return index;
    };

    const auto effectiveDeadline = [&]() {
        int deadline = std::min(waitDeadline, 250);
        if (pending) {
            deadline = std::min(250, std::max(waitDeadline, pendingAt + 70));
        }
        return deadline;
    };

    result.sends.push_back(Send{0, requestId, currentCell});

    std::vector<Event> orderedEvents = events;
    std::stable_sort(orderedEvents.begin(), orderedEvents.end(),
                     [](const Event& a, const Event& b) {
                         return a.at_ms < b.at_ms;
                     });

    std::size_t eventIndex = 0;
    while (true) {
        while (true) {
            const int deadline = effectiveDeadline();
            if (eventIndex >= orderedEvents.size()) {
                break;
            }
            const Event& event = orderedEvents[eventIndex];
            if (event.at_ms > deadline) {
                break;
            }

            ++eventIndex;
            if (event.request_id != requestId || event.cell_id != currentCell) {
                continue;
            }

            if (event.ack == Ack::Opened) {
                result.status = Status::Opened;
                result.cell_id = currentCell;
                result.end_ms = event.at_ms;
                return result;
            }
            if (event.ack == Ack::Pending) {
                if (!pending) {
                    pending = true;
                    pendingAt = event.at_ms;
                }
                continue;
            }
            if (event.ack == Ack::Jammed) {
                blockedSize[candidates[candidateIndex].size] = true;
            }

            ++candidateIndex;
            candidateIndex = skipBlocked(candidateIndex);
            if (!hasSelectable(candidateIndex)) {
                result.status = Status::AllRejected;
                result.cell_id = 0;
                result.end_ms = event.at_ms;
                return result;
            }
            if (event.at_ms >= 250) {
                result.status = Status::Deadline;
                result.cell_id = 0;
                result.end_ms = 250;
                return result;
            }

            ++requestId;
            currentCell = candidates[candidateIndex].id;
            retried = false;
            pending = false;
            pendingAt = 0;
            waitDeadline =
                event.at_ms + waitDurationFor(candidates[candidateIndex].size);
            result.sends.push_back(Send{event.at_ms, requestId, currentCell});
        }

        const int deadline = effectiveDeadline();
        if (deadline >= 250) {
            result.status = Status::Unknown;
            result.cell_id = currentCell;
            result.end_ms = 250;
            return result;
        }

        if (retried || pending) {
            result.status = Status::Unknown;
            result.cell_id = currentCell;
            result.end_ms = deadline;
            return result;
        }

        retried = true;
        const int resendTime = waitDeadline;
        waitDeadline =
            resendTime + waitDurationFor(candidates[candidateIndex].size);
        result.sends.push_back(Send{resendTime, requestId, currentCell});
    }
}

}  // namespace locker
