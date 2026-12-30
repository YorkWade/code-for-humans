#include "locker.hpp"

#include <algorithm>

namespace locker {
namespace {

bool isAvailable(const Cell& cell) {
    return cell.vacant && cell.online && !cell.reserved;
}

void appendAvailableIds(std::vector<int>& out,
                        const std::vector<Cell>& cells, Size size) {
    std::vector<int> ids;
    for (const Cell& cell : cells) {
        if (isAvailable(cell) && cell.size == size) {
            ids.push_back(cell.id);
        }
    }
    std::sort(ids.begin(), ids.end());
    out.insert(out.end(), ids.begin(), ids.end());
}

class CandidatePicker {
public:
    CandidatePicker(Size parcel, const std::vector<Cell>& cells) {
        if (parcel == Size::S) {
            appendAvailableIds(primary_, cells, Size::S);
            appendAvailableIds(primary_, cells, Size::M);
        } else if (parcel == Size::M) {
            appendAvailableIds(primary_, cells, Size::M);
            appendAvailableIds(reserve_, cells, Size::L);
        } else {
            appendAvailableIds(primary_, cells, Size::L);
        }
    }

    bool hasSelectable() const {
        if (primaryIndex_ < primary_.size()) {
            return true;
        }
        return reserve_.size() >= reserveIndex_ + 2;
    }

    int takeNext() {
        if (primaryIndex_ < primary_.size()) {
            return primary_[primaryIndex_++];
        }
        return reserve_[reserveIndex_++];
    }

private:
    std::vector<int> primary_;
    std::vector<int> reserve_;
    std::size_t primaryIndex_ = 0;
    std::size_t reserveIndex_ = 0;
};

bool matchesCurrentRequest(const Event& event, int requestId, int cellId) {
    return event.request_id == requestId && event.cell_id == cellId;
}

} // namespace

Result dispatch(Size parcel, const std::vector<Cell>& cells,
                const std::vector<Event>& events) {
    CandidatePicker picker(parcel, cells);
    if (!picker.hasSelectable()) {
        return Result{Status::NoAvailable, 0, 0, {}};
    }

    std::vector<Send> sends;
    int requestId = 1;
    int currentCellId = picker.takeNext();
    bool resendUsed = false;
    bool pendingSeen = false;
    int waitDeadline = 100;
    sends.push_back(Send{0, requestId, currentCellId});

    std::vector<Event> orderedEvents = events;
    std::stable_sort(orderedEvents.begin(), orderedEvents.end(),
                     [](const Event& left, const Event& right) {
                         return left.at_ms < right.at_ms;
                     });
    std::size_t eventIndex = 0;
    while (eventIndex < orderedEvents.size() &&
           orderedEvents[eventIndex].at_ms < 0) {
        ++eventIndex;
    }

    for (int now = 0; now <= 250; ++now) {
        while (eventIndex < orderedEvents.size() &&
               orderedEvents[eventIndex].at_ms == now) {
            const Event& event = orderedEvents[eventIndex++];
            if (!matchesCurrentRequest(event, requestId, currentCellId)) {
                continue;
            }
            if (event.ack == Ack::Pending) {
                if (!pendingSeen) {
                    pendingSeen = true;
                    waitDeadline = std::min(
                        250, std::max(waitDeadline, now + 70));
                }
                continue;
            }
            if (event.ack == Ack::Opened) {
                return Result{Status::Opened, currentCellId, now, sends};
            }

            if (!picker.hasSelectable()) {
                return Result{Status::AllRejected, 0, now, sends};
            }
            if (now >= 250) {
                return Result{Status::Deadline, 0, 250, sends};
            }
            ++requestId;
            currentCellId = picker.takeNext();
            resendUsed = false;
            pendingSeen = false;
            waitDeadline = now + 100;
            sends.push_back(Send{now, requestId, currentCellId});
        }

        if (now == 250) {
            return Result{Status::Unknown, currentCellId, 250, sends};
        }
        if (now == waitDeadline) {
            if (pendingSeen) {
                return Result{Status::Unknown, currentCellId, now, sends};
            }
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
