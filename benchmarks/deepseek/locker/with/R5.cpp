#include "locker.hpp"

#include <algorithm>
#include <array>

namespace locker {
namespace {

struct Choice {
    int id;
    Size size;
};

bool isAvailable(const Cell& cell) {
    return cell.vacant && cell.online && !cell.reserved;
}

int sizeIndex(Size size) {
    return static_cast<int>(size);
}

int waitWindow(Size cellSize) {
    return cellSize == Size::L ? 60 : 100;
}

class CandidatePicker {
public:
    CandidatePicker(Size parcel, const std::vector<Cell>& cells)
        : parcel_(parcel) {
        for (const Cell& cell : cells) {
            if (isAvailable(cell)) {
                ids_[sizeIndex(cell.size)].push_back(cell.id);
            }
        }
        for (std::vector<int>& ids : ids_) {
            std::sort(ids.begin(), ids.end());
        }
    }

    bool hasSelectable() const {
        if (parcel_ == Size::S) {
            return availableSize(Size::S) || availableSize(Size::M);
        }
        if (parcel_ == Size::M) {
            if (availableSize(Size::M)) {
                return true;
            }
            return reserveHasEnough();
        }
        return availableSize(Size::L);
    }

    Choice takeNext() {
        if (parcel_ == Size::S) {
            if (availableSize(Size::S)) {
                return takeFrom(Size::S);
            }
            return takeFrom(Size::M);
        }
        if (parcel_ == Size::M) {
            if (availableSize(Size::M)) {
                return takeFrom(Size::M);
            }
            return takeFrom(Size::L);
        }
        return takeFrom(Size::L);
    }

    void markJammed(Size size) {
        jammed_[sizeIndex(size)] = true;
    }

private:
    bool availableSize(Size size) const {
        int index = sizeIndex(size);
        return !jammed_[index] &&
               nextIndex_[index] < ids_[index].size();
    }

    bool reserveHasEnough() const {
        int index = sizeIndex(Size::L);
        return !jammed_[index] &&
               ids_[index].size() >= nextIndex_[index] + 2;
    }

    Choice takeFrom(Size size) {
        int index = sizeIndex(size);
        int id = ids_[index][nextIndex_[index]++];
        return Choice{id, size};
    }

    Size parcel_;
    std::array<std::vector<int>, 3> ids_;
    std::array<bool, 3> jammed_{false, false, false};
    std::array<std::size_t, 3> nextIndex_{0, 0, 0};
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
    Choice current = picker.takeNext();
    int currentCellId = current.id;
    Size currentCellSize = current.size;
    bool resendUsed = false;
    bool pendingSeen = false;
    int waitDeadline = waitWindow(currentCellSize);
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
            if (event.ack == Ack::Jammed) {
                picker.markJammed(currentCellSize);
            }

            if (!picker.hasSelectable()) {
                return Result{Status::AllRejected, 0, now, sends};
            }
            if (now >= 250) {
                return Result{Status::Deadline, 0, 250, sends};
            }
            ++requestId;
            Choice next = picker.takeNext();
            currentCellId = next.id;
            currentCellSize = next.size;
            resendUsed = false;
            pendingSeen = false;
            waitDeadline = now + waitWindow(currentCellSize);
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
                waitDeadline = now + waitWindow(currentCellSize);
            } else {
                return Result{Status::Unknown, currentCellId, now, sends};
            }
        }
    }

    return Result{Status::Unknown, currentCellId, 250, sends};
}

} // namespace locker
