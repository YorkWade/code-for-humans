#include "order.hpp"

#include <algorithm>
#include <unordered_set>

namespace shop {
namespace {

Money grossTotal(const Cart& cart) {
    return Money(cart.qty[0]) * cart.price[0] + Money(cart.qty[1]) * cart.price[1];
}

View createOrder(const Cart& cart) {
    View order;
    order.stock = cart.stock;
    for (int sku = 0; sku < 2; ++sku) {
        if (cart.qty[sku] > order.stock[0][sku] + order.stock[1][sku]) {
            order.result = Result::Rejected;
            return order;
        }
    }

    order.phase = Phase::Waiting;
    order.result = Result::Created;
    for (int sku = 0; sku < 2; ++sku) {
        int remaining = cart.qty[sku];
        for (int warehouse = 0; warehouse < 2; ++warehouse) {
            int& available = order.stock[warehouse][sku];
            int reserved = std::min(remaining, available);
            available -= reserved;
            order.held[warehouse][sku] = reserved;
            remaining -= reserved;
        }
    }

    const Money gross = grossTotal(cart);
    const Money member = cart.member ? gross / 10 : 0;
    const Money promotion = gross >= 10000 ? 1500 : 0;
    const Money coupon = gross >= 5000 ? std::min<Money>(gross, cart.coupon) : 0;
    const Money memberCoupon = cart.member && gross >= 12000 && coupon > 0
        ? coupon + (gross - coupon) * 8 / 100 : 0;
    order.discount = std::max({member, promotion, coupon, memberCoupon});
    const Money net = gross - order.discount;
    const Money freeShippingThreshold = cart.member ? 6500 : 8000;
    order.freight = net >= freeShippingThreshold ? 0 : 500;
    order.due = net + order.freight;
    return order;
}

void closeOrder(View& order) {
    order.phase = Phase::Closed;
    for (int warehouse = 0; warehouse < 2; ++warehouse) {
        for (int sku = 0; sku < 2; ++sku) {
            order.stock[warehouse][sku] += order.held[warehouse][sku];
        }
    }
    order.held = {};
}

int heldCount(const View& order, int sku) {
    return order.held[0][sku] + order.held[1][sku];
}

bool canTakeHeld(const View& order, int sku, int count) {
    return order.phase == Phase::Paid && sku >= 0 && sku < 2 &&
           count > 0 && count <= heldCount(order, sku);
}

bool ship(View& order, int sku, int count) {
    if (!canTakeHeld(order, sku, count))
        return false;

    const int fromFirst = std::min(count, order.held[0][sku]);
    order.held[0][sku] -= fromFirst;
    order.held[1][sku] -= count - fromFirst;
    order.shipped[sku] += count;
    return true;
}

bool reduce(View& order, int sku, int count) {
    if (!canTakeHeld(order, sku, count))
        return false;

    for (int warehouse = 1; warehouse >= 0; --warehouse) {
        int& held = order.held[warehouse][sku];
        const int released = std::min(count, held);
        held -= released;
        order.stock[warehouse][sku] += released;
        count -= released;
    }
    if (order.held == Warehouses{})
        order.phase = Phase::Closed;
    return true;
}

bool acceptReturn(View& order, int sku, int count) {
    if (order.phase != Phase::Paid && order.phase != Phase::Closed)
        return false;
    if (sku < 0 || sku >= 2 || count <= 0 || count > order.shipped[sku] - order.returned[sku])
        return false;

    order.returned[sku] += count;
    order.stock[0][sku] += count;
    return true;
}

Money totalClaim(const Cart& cart, const View& order) {
    if (!order.collected)
        return 0;
    if (order.phase == Phase::Closed &&
        (order.shipped == Pair{} || (cart.member && order.returned == order.shipped)))
        return order.due;

    const Money gross = grossTotal(cart);
    const Money net = gross - order.discount;
    Money claim = 0;
    Money offset = 0;
    for (int sku = 0; sku < 2; ++sku) {
        // Round at original order boundaries, including the preceding SKU.
        auto prefix = [&](int count) {
            return net * (offset + Money(count) * cart.price[sku]) / gross;
        };
        claim += prefix(order.returned[sku]) - prefix(0);
        const int kept = order.shipped[sku] + heldCount(order, sku);
        claim += prefix(cart.qty[sku]) - prefix(kept);
        offset += Money(cart.qty[sku]) * cart.price[sku];
    }
    return claim;
}

bool applyEvent(View& order, const Event& event) {
    switch (event.kind) {
    case Kind::Pay:
        if (order.collected || event.cents != order.due)
            return false;
        if (order.phase != Phase::Waiting && order.phase != Phase::Closed)
            return false;
        order.collected = true;
        if (order.phase == Phase::Waiting)
            order.phase = Phase::Paid;
        return true;

    case Kind::Tick:
        if (order.retryAt < 0 || event.time < order.retryAt)
            return false;
        ++order.attempts;
        order.retryAt = -1;
        return true;

    case Kind::Cancel:
        if (order.phase != Phase::Waiting && order.phase != Phase::Paid)
            return false;
        closeOrder(order);
        return true;

    case Kind::Ship:
        return ship(order, event.sku, event.count);
    case Kind::Reduce:
        return reduce(order, event.sku, event.count);
    case Kind::Return:
        return acceptReturn(order, event.sku, event.count);

    case Kind::Resume:
        if (order.claim <= order.refunded || order.retryAt != -2)
            return false;
        order.attempts = 1;
        order.retryAt = -1;
        return true;

    case Kind::Fail:
    case Kind::Success:
        if (order.claim == order.refunded || order.retryAt != -1)
            return false;
        if (event.kind == Kind::Success) {
            order.refunded = order.claim;
            order.attempts = 0;
        } else {
            order.retryAt = order.attempts == 3 ? -2 : event.time + 5 * order.attempts;
        }
        return true;
    }
    return false;
}

bool processNewEvent(View& order, const Event& event, int deadline) {
    const bool expired = order.phase == Phase::Waiting && event.time >= deadline;
    if (expired)
        closeOrder(order);
    const bool accepted = applyEvent(order, event);
    return expired || accepted;
}

} // namespace

std::vector<View> simulate(const Cart& cart, const std::vector<Event>& events) {
    std::vector<View> history;
    history.reserve(events.size() + 1);
    View order = createOrder(cart);
    history.push_back(order);

    std::unordered_set<int> seen;
    for (const Event& event : events) {
        if (!seen.insert(event.id).second) {
            order.result = Result::Duplicate;
        } else if (!processNewEvent(order, event, cart.deadline)) {
            order.result = Result::Ignored;
        } else {
            order.result = Result::Accepted;
            const Money claim = totalClaim(cart, order);
            if (order.claim == order.refunded && claim > order.refunded)
                order.attempts = 1;
            order.claim = claim;
        }
        history.push_back(order);
    }
    return history;
}

} // namespace shop
