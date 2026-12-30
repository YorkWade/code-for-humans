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
    for (const Cell& cell : cells) {
        const int cellSize = static_cast<int>(cell.size);
        if (parcelSize == 0 && cellSize == 2) {
            continue;
        }
        if (cell.vacant && cell.online && !cell.reserved && cellSize >= parcelSize) {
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

    Result result;
    result.status = Status::NoAvailable;
    result.cell_id = 0;
    result.end_ms = 0;

    std::vector<bool> rejected(candidates.size(), false);
    bool jammed[3] = {false, false, false};

    const auto chooseNext = [&]() -> int {
        auto available = [&](std::size_t index) {
            return !rejected[index] && !jammed[candidates[index].size];
        };

        if (parcelSize == 2) {
            for (std::size_t i = 0; i < candidates.size(); ++i) {
                if (candidates[i].size == 2 && available(i)) {
                    return static_cast<int>(i);
                }
            }
            return -1;
        }

        if (parcelSize == 0) {
            for (std::size_t i = 0; i < candidates.size(); ++i) {
                if (available(i)) {
                    return static_cast<int>(i);
                }
            }
            return -1;
        }

        for (std::size_t i = 0; i < candidates.size(); ++i) {
            if (candidates[i].size == 1 && available(i)) {
                return static_cast<int>(i);
            }
        }

        int lCount = 0;
        int firstL = -1;
        for (std::size_t i = 0; i < candidates.size(); ++i) {
            if (candidates[i].size == 2 && available(i)) {
                if (firstL < 0) {
                    firstL = static_cast<int>(i);
                }
                ++lCount;
            }
        }
        if (lCount >= 2) {
            return firstL;
        }
        return -1;
    };

    int currentIndex = chooseNext();
    if (currentIndex < 0) {
        return result;
    }

    const auto waitForSize = [](int size) {
        return size == 2 ? 60 : 100;
    };

    int requestId = 1;
    int currentCell = candidates[static_cast<std::size_t>(currentIndex)].id;
    int currentSize = candidates[static_cast<std::size_t>(currentIndex)].size;
    int waitDeadline = waitForSize(currentSize);
    bool retried = false;
    bool pendingSeen = false;

    result.sends.push_back(Send{0, requestId, currentCell});

    std::vector<Event> ordered(events);
    std::stable_sort(ordered.begin(), ordered.end(),
                     [](const Event& a, const Event& b) {
                         return a.at_ms < b.at_ms;
                     });

    std::size_t eventIndex = 0;
    while (true) {
        while (true) {
            const int deadline = std::min(waitDeadline, 250);
            if (eventIndex >= ordered.size()) {
                break;
            }
            const Event& event = ordered[eventIndex];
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
                if (!pendingSeen) {
                    pendingSeen = true;
                    const int pendingDeadline = event.at_ms + 70;
                    if (pendingDeadline > waitDeadline) {
                        waitDeadline = pendingDeadline;
                    }
                }
                continue;
            }

            if (event.ack == Ack::Jammed) {
                jammed[currentSize] = true;
            } else {
                rejected[static_cast<std::size_t>(currentIndex)] = true;
            }

            const int nextIndex = chooseNext();
            if (nextIndex < 0) {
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
            currentIndex = nextIndex;
            currentCell = candidates[static_cast<std::size_t>(currentIndex)].id;
            currentSize = candidates[static_cast<std::size_t>(currentIndex)].size;
            retried = false;
            pendingSeen = false;
            waitDeadline = event.at_ms + waitForSize(currentSize);
            result.sends.push_back(Send{event.at_ms, requestId, currentCell});
        }

        const int deadline = std::min(waitDeadline, 250);
        if (deadline >= 250) {
            result.status = Status::Unknown;
            result.cell_id = currentCell;
            result.end_ms = 250;
            return result;
        }

        if (pendingSeen || retried) {
            result.status = Status::Unknown;
            result.cell_id = currentCell;
            result.end_ms = deadline;
            return result;
        }

        retried = true;
        const int resendTime = waitDeadline;
        waitDeadline = resendTime + waitForSize(currentSize);
        result.sends.push_back(Send{resendTime, requestId, currentCell});
    }
}

}  // namespace locker
