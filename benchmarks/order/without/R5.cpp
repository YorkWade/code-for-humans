#include "order.hpp"
#include <algorithm>
#include <unordered_set>

namespace shop {
namespace {

Money gross(const Cart& cart) {
    return Money(cart.qty[0]) * cart.price[0] + Money(cart.qty[1]) * cart.price[1];
}

View createOrder(const Cart& cart) {
    View v;
    v.stock = cart.stock;
    for (int sku = 0; sku < 2; ++sku) {
        if (cart.qty[sku] > v.stock[0][sku] + v.stock[1][sku]) {
            v.result = Result::Rejected;
            return v;
        }
    }

    v.phase = Phase::Waiting;
    v.result = Result::Created;
    for (int sku = 0; sku < 2; ++sku) {
        int remaining = cart.qty[sku];
        for (int w = 0; w < 2; ++w) {
            int n = std::min(remaining, v.stock[w][sku]);
            v.stock[w][sku] -= n;
            v.held[w][sku] = n;
            remaining -= n;
        }
    }

    const Money total = gross(cart);
    Money memberCoupon = 0;
    if (cart.member && total >= 12000 && cart.coupon > 0) {
        const Money coupon = std::min<Money>(total, cart.coupon);
        memberCoupon = coupon + (total - coupon) * 8 / 100;
    }
    const Money best = std::max<Money>({cart.member ? total / 10 : 0,
                                        total >= 10000 ? 1500 : 0,
                                        total >= 5000 ? cart.coupon : 0,
                                        memberCoupon});
    v.discount = std::min(total, best);
    const Money net = total - v.discount;
    const Money freeShippingThreshold = cart.member ? 6500 : 8000;
    v.freight = net >= freeShippingThreshold ? 0 : 500;
    v.due = net + v.freight;
    return v;
}

void closeOrder(View& v) {
    for (int w = 0; w < 2; ++w) {
        for (int sku = 0; sku < 2; ++sku) {
            v.stock[w][sku] += v.held[w][sku];
            v.held[w][sku] = 0;
        }
    }
    v.phase = Phase::Closed;
}

int heldCount(const View& v, int sku) {
    return v.held[0][sku] + v.held[1][sku];
}

void startRefund(View& v) {
    v.attempts = 1;
    v.retryAt = -1;
}

void updateClaim(const Cart& cart, View& v) {
    if (!v.collected) return;

    const Money total = gross(cart);
    const Money net = total - v.discount;
    Money claim = 0;
    Money offset = 0;
    for (int sku = 0; sku < 2; ++sku) {
        // Global prefix rounding prices both the returned head and cancelled tail.
        auto prefix = [&](int n) {
            return net * (offset + Money(n) * cart.price[sku]) / total;
        };
        claim += prefix(v.returned[sku]) - prefix(0);
        const int kept = v.shipped[sku] + heldCount(v, sku);
        claim += prefix(cart.qty[sku]) - prefix(kept);
        offset += Money(cart.qty[sku]) * cart.price[sku];
    }
    const bool refundFreight = cart.member ? v.returned == v.shipped : v.shipped == Pair{};
    if (v.phase == Phase::Closed && refundFreight)
        claim += v.freight;

    if (v.claim == v.refunded && claim > v.refunded) {
        startRefund(v);
    }
    v.claim = claim;
}

bool validQuantity(const Event& e) {
    return e.sku >= 0 && e.sku < 2 && e.count > 0;
}

bool applyEvent(View& v, const Event& e) {
    switch (e.kind) {
    case Kind::Pay:
        if (v.collected || e.cents != v.due) return false;
        if (v.phase != Phase::Waiting && v.phase != Phase::Closed) return false;
        v.collected = true;
        if (v.phase == Phase::Waiting) v.phase = Phase::Paid;
        return true;
    case Kind::Tick:
        if (v.retryAt < 0 || e.time < v.retryAt) return false;
        ++v.attempts;
        v.retryAt = -1;
        return true;
    case Kind::Cancel:
        if (v.phase != Phase::Waiting && v.phase != Phase::Paid) return false;
        closeOrder(v);
        return true;
    case Kind::Ship: {
        if (v.phase != Phase::Paid || !validQuantity(e)) return false;
        const int sku = e.sku;
        if (e.count > heldCount(v, sku)) return false;
        const int first = std::min(e.count, v.held[0][sku]);
        v.held[0][sku] -= first;
        v.held[1][sku] -= e.count - first;
        v.shipped[sku] += e.count;
        return true;
    }
    case Kind::Reduce: {
        if (v.phase != Phase::Paid || !validQuantity(e)) return false;
        const int sku = e.sku;
        if (e.count > heldCount(v, sku)) return false;
        int remaining = e.count;
        for (int w = 1; w >= 0; --w) {
            const int n = std::min(remaining, v.held[w][sku]);
            v.held[w][sku] -= n;
            v.stock[w][sku] += n;
            remaining -= n;
        }
        if (v.held == Warehouses{}) v.phase = Phase::Closed;
        return true;
    }
    case Kind::Return: {
        if (v.phase != Phase::Paid && v.phase != Phase::Closed) return false;
        const int sku = e.sku;
        if (!validQuantity(e) || e.count > v.shipped[sku] - v.returned[sku]) return false;
        v.returned[sku] += e.count;
        v.stock[0][sku] += e.count;
        return true;
    }
    case Kind::Resume:
        if (v.claim <= v.refunded || v.retryAt != -2) return false;
        startRefund(v);
        return true;
    case Kind::Fail:
    case Kind::Success:
        if (v.claim <= v.refunded || v.retryAt != -1) return false;
        if (e.kind == Kind::Success) {
            v.refunded = v.claim;
            v.attempts = 0;
        } else {
            v.retryAt = v.attempts == 3 ? -2 : e.time + 5 * v.attempts;
        }
        return true;
    }
    return false;
}

} // namespace

std::vector<View> simulate(const Cart& cart, const std::vector<Event>& events) {
    View v = createOrder(cart);
    std::vector<View> history;
    history.reserve(events.size() + 1);
    history.push_back(v);
    std::unordered_set<int> seen;
    for (const Event& e : events) {
        if (!seen.insert(e.id).second) {
            v.result = Result::Duplicate;
        } else {
            const bool expired = v.phase == Phase::Waiting && e.time >= cart.deadline;
            if (expired) closeOrder(v);
            const bool applied = v.phase != Phase::Invalid && applyEvent(v, e);
            if (applied || expired) {
                updateClaim(cart, v);
                v.result = Result::Accepted;
            } else {
                v.result = Result::Ignored;
            }
        }
        history.push_back(v);
    }
    return history;
}

}
