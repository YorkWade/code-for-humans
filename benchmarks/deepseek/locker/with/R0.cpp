#include "locker.hpp"

#include <algorithm>

namespace locker {
namespace {

bool isSuitable(const Cell& cell, Size parcel) {
    return cell.vacant && cell.online && !cell.reserved &&
           static_cast<int>(cell.size) >= static_cast<int>(parcel);
}

std::vector<Cell> candidateCells(Size parcel, const std::vector<Cell>& cells) {
    std::vector<Cell> candidates;
    for (const Cell& cell : cells) {
        if (isSuitable(cell, parcel)) {
            candidates.push_back(cell);
        }
    }
    std::sort(candidates.begin(), candidates.end(),
              [](const Cell& left, const Cell& right) {
                  if (left.size != right.size) {
                      return static_cast<int>(left.size) <
                             static_cast<int>(right.size);
                  }
                  return left.id < right.id;
              });
    return candidates;
}

bool matchesCurrentRequest(const Event& event, int requestId, int cellId) {
    return event.request_id == requestId && event.cell_id == cellId;
}

} // namespace

Result dispatch(Size parcel, const std::vector<Cell>& cells,
                const std::vector<Event>& events) {
    std::vector<Cell> candidates = candidateCells(parcel, cells);
    if (candidates.empty()) {
        return Result{Status::NoAvailable, 0, 0, {}};
    }

    std::vector<Send> sends;
    std::size_t candidateIndex = 0;
    int requestId = 1;
    int currentCellId = candidates[0].id;
    bool resendUsed = false;
    int waitDeadline = 100;
    sends.push_back(Send{0, requestId, currentCellId});

    std::size_t eventIndex = 0;
    while (eventIndex < events.size() && events[eventIndex].at_ms < 0) {
        ++eventIndex;
    }

    for (int now = 0; now <= 250; ++now) {
        while (eventIndex < events.size() &&
               events[eventIndex].at_ms == now) {
            const Event& event = events[eventIndex++];
            if (!matchesCurrentRequest(event, requestId, currentCellId)) {
                continue;
            }
            if (event.ack == Ack::Opened) {
                return Result{Status::Opened, currentCellId, now, sends};
            }

            ++candidateIndex;
            if (candidateIndex >= candidates.size()) {
                return Result{Status::AllRejected, 0, now, sends};
            }
            if (now >= 250) {
                return Result{Status::Deadline, 0, 250, sends};
            }
            ++requestId;
            currentCellId = candidates[candidateIndex].id;
            resendUsed = false;
            waitDeadline = now + 100;
            sends.push_back(Send{now, requestId, currentCellId});
        }

        if (now == 250) {
            return Result{Status::Unknown, currentCellId, 250, sends};
        }
        if (now == waitDeadline) {
            if (!resendUsed) {
                resendUsed = true;
                sends.push_back(Send{now, requestId, currentCellId});
                waitDeadline = now + 100;
            } else {
                return Result{Status::Unknown, currentCellId, now, sends};
            }
        }
    }

    return Result{Status::Unknown, currentCellId, 250, sends};
}

} // namespace locker
