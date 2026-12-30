#include "locker.hpp"

#include <algorithm>

namespace locker {
namespace {

struct Choice {
    int id;
    Size size;
};

bool isAvailable(const Cell& cell) {
    return cell.vacant && cell.online && !cell.reserved;
}

void appendAvailableChoices(std::vector<Choice>& out,
                            const std::vector<Cell>& cells, Size size) {
    std::vector<Choice> choices;
    for (const Cell& cell : cells) {
        if (isAvailable(cell) && cell.size == size) {
            choices.push_back(Choice{cell.id, cell.size});
        }
    }
    std::sort(choices.begin(), choices.end(),
              [](const Choice& left, const Choice& right) {
                  return left.id < right.id;
              });
    out.insert(out.end(), choices.begin(), choices.end());
}

int waitWindow(Size cellSize) {
    return cellSize == Size::L ? 60 : 100;
}

class CandidatePicker {
public:
    CandidatePicker(Size parcel, const std::vector<Cell>& cells) {
        if (parcel == Size::S) {
            appendAvailableChoices(primary_, cells, Size::S);
            appendAvailableChoices(primary_, cells, Size::M);
        } else if (parcel == Size::M) {
            appendAvailableChoices(primary_, cells, Size::M);
            appendAvailableChoices(reserve_, cells, Size::L);
        } else {
            appendAvailableChoices(primary_, cells, Size::L);
        }
    }

    bool hasSelectable() const {
        if (primaryIndex_ < primary_.size()) {
            return true;
        }
        return reserve_.size() >= reserveIndex_ + 2;
    }

    Choice takeNext() {
        if (primaryIndex_ < primary_.size()) {
            return primary_[primaryIndex_++];
        }
        return reserve_[reserveIndex_++];
    }

private:
    std::vector<Choice> primary_;
    std::vector<Choice> reserve_;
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
