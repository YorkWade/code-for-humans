#include "order.hpp"
#include <algorithm>
#include <unordered_set>

namespace shop {
namespace {
class Order {
    const Cart& cart;
    View state;
    std::unordered_set<int> seen;
    std::array<std::vector<Money>, 2> prefix;

    void price() {
        const Money gross = cart.qty[0] * cart.price[0] + cart.qty[1] * cart.price[1];
        const Money member = cart.member ? gross / 10 : 0;
        const Money threshold = gross >= 10000 ? 1500 : 0;
        const Money coupon = gross >= 5000 ? cart.coupon : 0;
        Money stacked = 0;
        if (cart.member && gross >= 12000 && coupon > 0) {
            const Money applied = std::min(gross, coupon);
            stacked = applied + (gross - applied) * 8 / 100;
        }
        state.discount = std::min(gross, std::max({member, threshold, coupon, stacked}));
        const Money net = gross - state.discount;
        const Money freeShippingThreshold = cart.member ? 6500 : 8000;
        state.freight = net >= freeShippingThreshold ? 0 : 500;
        state.due = net + state.freight;

        Money subtotal = 0;
        for (int sku = 0; sku < 2; ++sku) {
            const Money base = net * subtotal / gross;
            prefix[sku].push_back(0);
            for (int i = 0; i < cart.qty[sku]; ++i) {
                subtotal += cart.price[sku];
                prefix[sku].push_back(net * subtotal / gross - base);
            }
        }
    }

    void close() {
        state.phase = Phase::Closed;
        for (int w = 0; w < 2; ++w) {
            for (int sku = 0; sku < 2; ++sku) {
                state.stock[w][sku] += state.held[w][sku];
                state.held[w][sku] = 0;
            }
        }
    }

    int held(int sku) const {
        return state.held[0][sku] + state.held[1][sku];
    }

    bool canUseHeld(int sku, int count) const {
        return state.phase == Phase::Paid && sku >= 0 && sku < 2 &&
               count > 0 && count <= held(sku);
    }

    bool reduce(int sku, int count) {
        if (!canUseHeld(sku, count)) return false;
        for (int w = 1; w >= 0; --w) {
            const int released = std::min(count, state.held[w][sku]);
            state.held[w][sku] -= released;
            state.stock[w][sku] += released;
            count -= released;
        }
        if (state.held == Warehouses{}) state.phase = Phase::Closed;
        return true;
    }

    bool ship(int sku, int count) {
        if (!canUseHeld(sku, count)) return false;
        const int first = std::min(count, state.held[0][sku]);
        state.held[0][sku] -= first;
        state.held[1][sku] -= count - first;
        state.shipped[sku] += count;
        return true;
    }

    bool receiveReturn(int sku, int count) {
        if (sku < 0 || sku >= 2 || count <= 0 ||
            count > state.shipped[sku] - state.returned[sku]) return false;
        state.returned[sku] += count;
        state.stock[0][sku] += count;
        return true;
    }

    void startRefund() {
        state.attempts = 1;
        state.retryAt = -1;
    }

    void updateClaim() {
        if (!state.collected) return;
        Money claim = 0;
        for (int sku = 0; sku < 2; ++sku) {
            const auto& amounts = prefix[sku];
            claim += amounts[state.returned[sku]];
            const int uncanceled = state.shipped[sku] + held(sku);
            claim += amounts.back() - amounts[uncanceled];
        }
        const bool refundFreight = cart.member ? state.shipped == state.returned
                                               : state.shipped == Pair{};
        if (state.phase == Phase::Closed && refundFreight) claim += state.freight;
        if (state.claim == state.refunded && claim > state.refunded)
            startRefund();
        state.claim = claim;
    }

    bool apply(const Event& event) {
        const bool processing = state.claim > state.refunded && state.retryAt == -1;
        switch (event.kind) {
        case Kind::Pay:
            if (state.collected || event.cents != state.due) return false;
            state.collected = true;
            if (state.phase == Phase::Waiting) state.phase = Phase::Paid;
            return true;
        case Kind::Cancel:
            if (state.phase == Phase::Closed) return false;
            close();
            return true;
        case Kind::Tick:
            if (state.retryAt < 0 || event.time < state.retryAt) return false;
            ++state.attempts;
            state.retryAt = -1;
            return true;
        case Kind::Reduce:
            return reduce(event.sku, event.count);
        case Kind::Ship:
            return ship(event.sku, event.count);
        case Kind::Return:
            return receiveReturn(event.sku, event.count);
        case Kind::Resume:
            if (state.claim <= state.refunded || state.retryAt != -2) return false;
            startRefund();
            return true;
        case Kind::Success:
            if (!processing) return false;
            state.refunded = state.claim;
            state.attempts = 0;
            return true;
        case Kind::Fail:
            if (!processing) return false;
            state.retryAt = state.attempts == 3 ? -2 : event.time + 5 * state.attempts;
            return true;
        }
        return false;
    }

public:
    explicit Order(const Cart& input) : cart(input) {
        state.stock = cart.stock;
        for (int sku = 0; sku < 2; ++sku) {
            if (cart.qty[sku] > cart.stock[0][sku] + cart.stock[1][sku]) {
                state.result = Result::Rejected;
                return;
            }
        }
        for (int sku = 0; sku < 2; ++sku) {
            int remaining = cart.qty[sku];
            for (int w = 0; w < 2; ++w) {
                const int reserved = std::min(remaining, state.stock[w][sku]);
                state.held[w][sku] = reserved;
                state.stock[w][sku] -= reserved;
                remaining -= reserved;
            }
        }
        price();
        state.phase = Phase::Waiting;
        state.result = Result::Created;
    }

    const View& initial() const { return state; }

    const View& handle(const Event& event) {
        if (!seen.insert(event.id).second) {
            state.result = Result::Duplicate;
            return state;
        }
        state.result = Result::Ignored;
        if (state.phase == Phase::Invalid) return state;

        const bool expired = state.phase == Phase::Waiting && event.time >= cart.deadline;
        if (expired) close();
        const bool accepted = apply(event);
        if (expired || accepted) {
            updateClaim();
            state.result = Result::Accepted;
        }
        return state;
    }
};
}

std::vector<View> simulate(const Cart& cart, const std::vector<Event>& events) {
    Order order(cart);
    std::vector<View> history;
    history.reserve(events.size() + 1);
    history.push_back(order.initial());
    for (const auto& event : events) history.push_back(order.handle(event));
    return history;
}
}
