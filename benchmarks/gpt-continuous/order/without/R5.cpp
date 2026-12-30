#include "order.hpp"
#include <algorithm>
#include <unordered_set>

namespace shop {
namespace {
struct Order {
    const Cart& cart;
    View v;
    Money gross = 0;

    explicit Order(const Cart& c) : cart(c) {
        v.stock = c.stock;
        v.result = Result::Rejected;
        for (int s = 0; s < 2; ++s) {
            if (c.qty[s] > c.stock[0][s] + c.stock[1][s]) return;
            gross += Money(c.qty[s]) * c.price[s];
        }
        v.phase = Phase::Waiting;
        v.result = Result::Created;
        for (int s = 0; s < 2; ++s) {
            int left = c.qty[s];
            for (int w = 0; w < 2; ++w) {
                int n = std::min(left, v.stock[w][s]);
                v.stock[w][s] -= n;
                v.held[w][s] = n;
                left -= n;
            }
        }
        v.discount = std::min(gross, std::max<Money>({c.member ? gross/10 : 0,
            gross >= 10000 ? 1500 : 0, gross >= 5000 ? c.coupon : 0}));
        if (c.member && gross >= 12000 && c.coupon > 0) {
            const Money coupon = std::min<Money>(c.coupon, gross);
            v.discount = std::max(v.discount, coupon + (gross - coupon) * 8 / 100);
        }
        v.freight = gross - v.discount >= (c.member ? 6500 : 8000) ? 0 : 500;
        v.due = gross - v.discount + v.freight;
    }

    void close() {
        v.phase = Phase::Closed;
        for (int w = 0; w < 2; ++w)
            for (int s = 0; s < 2; ++s) {
                v.stock[w][s] += v.held[w][s];
                v.held[w][s] = 0;
            }
    }

    Money prefix(int s, int count) const {
        Money x = s == 0 ? 0 : cart.qty[0] * cart.price[0];
        x += count * cart.price[s];
        return (gross - v.discount) * x / gross;
    }

    void updateClaim() {
        if (!v.collected) return;
        Money total = 0;
        for (int s = 0; s < 2; ++s) {
            total += prefix(s, v.returned[s]) - prefix(s, 0);
            const int retained = v.shipped[s] + v.held[0][s] + v.held[1][s];
            total += prefix(s, cart.qty[s]) - prefix(s, retained);
        }
        const bool refundFreight = cart.member ? v.shipped == v.returned : v.shipped == Pair{};
        if (v.phase == Phase::Closed && refundFreight) total += v.freight;
        if (total > v.refunded && v.claim == v.refunded) v.attempts = 1;
        v.claim = total;
    }

    bool apply(const Event& e) {
        if (v.phase == Phase::Invalid) return false;
        if (e.kind == Kind::Resume) {
            if (v.retryAt != -2 || v.claim <= v.refunded) return false;
            v.attempts = 1;
            v.retryAt = -1;
            return true;
        }
        const int s = e.sku;
        const bool valid = s >= 0 && s < 2 && e.count > 0;
        switch (e.kind) {
        case Kind::Pay:
            if (v.collected || e.cents != v.due) return false;
            v.collected = true;
            if (v.phase == Phase::Waiting) v.phase = Phase::Paid;
            return true;
        case Kind::Tick:
            if (v.retryAt < 0 || e.time < v.retryAt) return false;
            ++v.attempts;
            v.retryAt = -1;
            return true;
        case Kind::Cancel:
            if (v.phase == Phase::Closed) return false;
            close();
            return true;
        case Kind::Ship: {
            if (v.phase != Phase::Paid || !valid || e.count > v.held[0][s] + v.held[1][s])
                return false;
            int first = std::min(e.count, v.held[0][s]);
            v.held[0][s] -= first;
            v.held[1][s] -= e.count - first;
            v.shipped[s] += e.count;
            return true;
        }
        case Kind::Reduce: {
            if (v.phase != Phase::Paid || !valid || e.count > v.held[0][s] + v.held[1][s])
                return false;
            int left = e.count;
            for (int w = 1; w >= 0; --w) {
                const int n = std::min(left, v.held[w][s]);
                v.held[w][s] -= n;
                v.stock[w][s] += n;
                left -= n;
            }
            if (v.held == Warehouses{}) close();
            return true;
        }
        case Kind::Return:
            if (!valid || e.count > v.shipped[s] - v.returned[s]) return false;
            v.returned[s] += e.count;
            v.stock[0][s] += e.count;
            return true;
        case Kind::Fail:
        case Kind::Success:
            if (v.claim <= v.refunded || v.retryAt != -1) return false;
            if (e.kind == Kind::Success) {
                v.refunded = v.claim;
                v.attempts = 0;
            } else v.retryAt = v.attempts == 3 ? -2 : e.time + 5*v.attempts;
            return true;
        default:
            return false;
        }
    }
};
}

std::vector<View> simulate(const Cart& cart, const std::vector<Event>& events) {
    Order order(cart);
    std::vector<View> views{order.v};
    std::unordered_set<int> seen;
    for (const auto& e : events) {
        if (!seen.insert(e.id).second) order.v.result = Result::Duplicate;
        else {
            const bool expired = order.v.phase == Phase::Waiting && e.time >= cart.deadline;
            if (expired) order.close();
            const bool accepted = order.apply(e);
            if (accepted || expired) {
                order.updateClaim();
                order.v.result = Result::Accepted;
            } else order.v.result = Result::Ignored;
        }
        views.push_back(order.v);
    }
    return views;
}
}
