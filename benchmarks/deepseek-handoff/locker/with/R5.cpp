#include "locker.hpp"

#include <algorithm>

namespace locker {
namespace {

bool isSuitable(const Cell& cell, Size parcel) {
    return cell.vacant && cell.online && !cell.reserved &&
           static_cast<int>(cell.size) >= static_cast<int>(parcel);
}

bool wasRejected(const std::vector<int>& rejected, int cellId) {
    return std::find(rejected.begin(), rejected.end(), cellId) != rejected.end();
}

const Cell* nextCandidate(Size parcel, const std::vector<Cell>& cells,
                          const std::vector<int>& rejected) {
    const Cell* best = nullptr;
    if (parcel == Size::S) {
        for (const Cell& cell : cells) {
            if (!isSuitable(cell, parcel) || wasRejected(rejected, cell.id) ||
                cell.size == Size::L) {
                continue;
            }
            if (best == nullptr ||
                static_cast<int>(cell.size) < static_cast<int>(best->size) ||
                (cell.size == best->size && cell.id < best->id)) {
                best = &cell;
            }
        }
        return best;
    }

    if (parcel == Size::M) {
        for (const Cell& cell : cells) {
            if (!isSuitable(cell, parcel) || wasRejected(rejected, cell.id) ||
                cell.size != Size::M) {
                continue;
            }
            if (best == nullptr || cell.id < best->id) {
                best = &cell;
            }
        }
        if (best != nullptr) {
            return best;
        }
    }

    int largeCount = 0;
    const Cell* smallestLarge = nullptr;
    for (const Cell& cell : cells) {
        if (!isSuitable(cell, parcel) || wasRejected(rejected, cell.id) ||
            cell.size != Size::L) {
            continue;
        }
        ++largeCount;
        if (smallestLarge == nullptr || cell.id < smallestLarge->id) {
            smallestLarge = &cell;
        }
    }
    if (parcel == Size::M) {
        return largeCount >= 2 ? smallestLarge : nullptr;
    }
    return smallestLarge;
}

bool matchesCurrentRequest(const Event& event, int requestId, int cellId) {
    return event.request_id == requestId && event.cell_id == cellId;
}

int sendWaitMs(Size cellSize) {
    return cellSize == Size::L ? 60 : 100;
}

} // namespace

Result dispatch(Size parcel, const std::vector<Cell>& cells,
                const std::vector<Event>& events) {
    std::vector<int> rejected;
    const Cell* initial = nextCandidate(parcel, cells, rejected);
    if (initial == nullptr) {
        return Result{Status::NoAvailable, 0, 0, {}};
    }

    std::vector<Send> sends;
    int requestId = 1;
    int currentCellId = initial->id;
    bool resendUsed = false;
    bool pendingSeen = false;
    int waitMs = sendWaitMs(initial->size);
    int waitDeadline = waitMs;
    sends.push_back(Send{0, requestId, currentCellId});

    std::vector<Event> orderedEvents = events;
    std::stable_sort(orderedEvents.begin(), orderedEvents.end(),
                     [](const Event& lhs, const Event& rhs) {
                         return lhs.at_ms < rhs.at_ms;
                     });

    std::size_t eventIndex = 0;
    while (eventIndex < orderedEvents.size() && orderedEvents[eventIndex].at_ms < 0) {
        ++eventIndex;
    }

    for (int now = 0; now <= 250; ++now) {
        while (eventIndex < orderedEvents.size() &&
               orderedEvents[eventIndex].at_ms == now) {
            const Event& event = orderedEvents[eventIndex++];
            if (!matchesCurrentRequest(event, requestId, currentCellId)) {
                continue;
            }
            if (event.ack == Ack::Opened) {
                return Result{Status::Opened, currentCellId, now, sends};
            }
            if (event.ack == Ack::Pending) {
                if (!pendingSeen) {
                    pendingSeen = true;
                    waitDeadline =
                        std::min(250, std::max(waitDeadline, now + 70));
                }
                continue;
            }

            if (event.ack == Ack::Jammed) {
                for (const Cell& cell : cells) {
                    if (cell.id == currentCellId) {
                        const Size brokenSize = cell.size;
                        for (const Cell& grouped : cells) {
                            if (grouped.size == brokenSize) {
                                rejected.push_back(grouped.id);
                            }
                        }
                        break;
                    }
                }
            } else {
                rejected.push_back(currentCellId);
            }
            const Cell* next = nextCandidate(parcel, cells, rejected);
            if (next == nullptr) {
                return Result{Status::AllRejected, 0, now, sends};
            }
            if (now >= 250) {
                return Result{Status::Deadline, 0, 250, sends};
            }
            ++requestId;
            currentCellId = next->id;
            resendUsed = false;
            pendingSeen = false;
            waitMs = sendWaitMs(next->size);
            waitDeadline = now + waitMs;
            sends.push_back(Send{now, requestId, currentCellId});
        }

        if (now == 250) {
            return Result{Status::Unknown, currentCellId, 250, sends};
        }
        if (now == waitDeadline) {
            if (!pendingSeen && !resendUsed) {
                resendUsed = true;
                sends.push_back(Send{now, requestId, currentCellId});
                waitDeadline = now + waitMs;
            } else {
                return Result{Status::Unknown, currentCellId, now, sends};
            }
        }
    }

    return Result{Status::Unknown, currentCellId, 250, sends};
}

} // namespace locker
