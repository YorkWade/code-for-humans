#pragma once
#include <array>
#include <vector>
namespace shop {
using Money = long long;
using Pair = std::array<int,2>;
using Warehouses = std::array<Pair,2>;
struct Cart {
    Pair qty, price;
    Warehouses stock;
    bool member;
    int coupon, deadline;
};
enum class Kind { Pay, Tick, Ship, Cancel, Return, Fail, Success };
struct Event {
    int id, time;
    Kind kind;
    int sku = 0, count = 0;
    Money cents = 0;
};
enum class Phase { Invalid, Waiting, Paid, Closed };
enum class Result { Created, Rejected, Duplicate, Ignored, Accepted };
struct View {
    Phase phase = Phase::Invalid;
    Result result = Result::Ignored;
    Money discount=0, freight=0, due=0;
    bool collected=false;
    Warehouses stock{}, held{};
    Pair shipped{}, returned{};
    Money claim=0, refunded=0;
    int attempts=0, retryAt=-1;
};
std::vector<View> simulate(const Cart&, const std::vector<Event>&);
}
