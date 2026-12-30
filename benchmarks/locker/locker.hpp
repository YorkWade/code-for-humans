#pragma once
#include <vector>

namespace locker {
enum class Size { S, M, L };
enum class Ack { Opened, Rejected };
enum class Status { Opened, NoAvailable, AllRejected, Unknown, Deadline };

struct Cell {
    int id;
    Size size;
    bool vacant;
    bool online;
    bool reserved;
};

struct Event {
    int at_ms;
    int request_id;
    int cell_id;
    Ack ack;
};

struct Send {
    int at_ms;
    int request_id;
    int cell_id;
    constexpr bool operator==(const Send& other) const noexcept {
        return at_ms == other.at_ms && request_id == other.request_id
            && cell_id == other.cell_id;
    }
    constexpr bool operator!=(const Send& other) const noexcept { return !(*this == other); }
};

struct Result {
    Status status;
    int cell_id;
    int end_ms;
    std::vector<Send> sends;
    bool operator==(const Result& other) const {
        return status == other.status && cell_id == other.cell_id
            && end_ms == other.end_ms && sends == other.sends;
    }
    bool operator!=(const Result& other) const { return !(*this == other); }
};

Result dispatch(Size parcel, const std::vector<Cell>& cells,
                const std::vector<Event>& events);
} // namespace locker
