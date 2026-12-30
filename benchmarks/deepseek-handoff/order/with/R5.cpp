#include "order.hpp"

#include <algorithm>
#include <unordered_set>

namespace shop {
namespace {

using PieceRefunds = std::array<std::vector<Money>, 2>;

Money originalTotal(const Cart& cart) {
    return static_cast<Money>(cart.qty[0]) * cart.price[0] +
           static_cast<Money>(cart.qty[1]) * cart.price[1];
}

Money bestDiscount(const Cart& cart, Money total) {
    Money memberDiscount = cart.member ? total / 10 : 0;
    Money thresholdDiscount = total >= 10000 ? 1500 : 0;
    Money couponDiscount = total >= 5000 ? cart.coupon : 0;
    Money stackedDiscount = 0;
    if (cart.member && total >= 12000 && cart.coupon > 0) {
        Money couponPart = std::min<Money>(cart.coupon, total);
        stackedDiscount = couponPart + (total - couponPart) * 8 / 100;
    }
    Money discount =
        std::max({memberDiscount, thresholdDiscount, couponDiscount, stackedDiscount});
    return std::min(discount, total);
}

Money prefixRefund(Money net, Money gross, Money prefix) {
    return net * prefix / gross;
}

PieceRefunds buildPieceRefunds(const Cart& cart, Money net) {
    PieceRefunds pieces;
    Money gross = originalTotal(cart);
    Money prefix = 0;
    for (int sku = 0; sku < 2; ++sku) {
        pieces[sku].reserve(static_cast<std::size_t>(cart.qty[sku]));
        for (int i = 0; i < cart.qty[sku]; ++i) {
            Money nextPrefix = prefix + cart.price[sku];
            pieces[sku].push_back(
                prefixRefund(net, gross, nextPrefix) -
                prefixRefund(net, gross, prefix));
            prefix = nextPrefix;
        }
    }
    return pieces;
}

struct Order {
    View view;
    Pair qty{};
    Pair reduced{};
    int deadline = 0;
    bool member = false;
    bool freightClaimed = false;
    PieceRefunds pieceRefunds;

    Money outstandingRefund() const {
        return view.claim - view.refunded;
    }

    Money piecesRefund(int sku, int begin, int end) const {
        Money refund = 0;
        for (int i = begin; i < end; ++i) {
            refund += pieceRefunds[sku][static_cast<std::size_t>(i)];
        }
        return refund;
    }

    void returnAllHeld() {
        for (int warehouse = 0; warehouse < 2; ++warehouse) {
            for (int sku = 0; sku < 2; ++sku) {
                view.stock[warehouse][sku] += view.held[warehouse][sku];
                view.held[warehouse][sku] = 0;
            }
        }
    }

    void addClaim(Money amount) {
        if (amount <= 0) {
            return;
        }
        bool refundInProgress = outstandingRefund() > 0;
        view.claim += amount;
        if (!refundInProgress && outstandingRefund() > 0) {
            view.attempts = 1;
            view.retryAt = -1;
        }
    }

    void claimFreightIfEligible() {
        if (freightClaimed || !view.collected || view.phase != Phase::Closed) {
            return;
        }
        bool eligible = view.shipped[0] == 0 && view.shipped[1] == 0;
        if (member) {
            eligible = view.returned[0] == view.shipped[0] &&
                       view.returned[1] == view.shipped[1];
        }
        if (eligible) {
            freightClaimed = true;
            addClaim(view.freight);
        }
    }

    bool acceptPayment(const Event& event) {
        if (view.collected || event.cents != view.due) {
            return false;
        }
        if (view.phase == Phase::Waiting) {
            view.collected = true;
            view.phase = Phase::Paid;
            return true;
        }
        if (view.phase == Phase::Closed) {
            view.collected = true;
            addClaim(view.due);
            freightClaimed = true;
            return true;
        }
        return false;
    }

    bool acceptTick(const Event& event) {
        bool changed = false;
        if (view.phase == Phase::Waiting && event.time >= deadline) {
            view.phase = Phase::Closed;
            returnAllHeld();
            changed = true;
        }
        if (view.retryAt >= 0 && event.time >= view.retryAt) {
            ++view.attempts;
            view.retryAt = -1;
            changed = true;
        }
        return changed;
    }

    bool acceptCancel() {
        if (view.phase != Phase::Waiting && view.phase != Phase::Paid) {
            return false;
        }
        bool wasPaid = view.collected;
        view.phase = Phase::Closed;
        returnAllHeld();
        if (wasPaid) {
            Money additionalClaim = 0;
            for (int sku = 0; sku < 2; ++sku) {
                additionalClaim +=
                    piecesRefund(sku, view.shipped[sku], qty[sku] - reduced[sku]);
            }
            addClaim(additionalClaim);
            claimFreightIfEligible();
        }
        return true;
    }

    bool acceptShip(const Event& event) {
        if (view.phase != Phase::Paid || event.sku < 0 || event.sku > 1 ||
            event.count <= 0) {
            return false;
        }
        int available = view.held[0][event.sku] + view.held[1][event.sku];
        if (event.count > available) {
            return false;
        }
        int remaining = event.count;
        for (int warehouse = 0; warehouse < 2; ++warehouse) {
            int taken = std::min(remaining, view.held[warehouse][event.sku]);
            view.held[warehouse][event.sku] -= taken;
            remaining -= taken;
        }
        view.shipped[event.sku] += event.count;
        return true;
    }

    bool acceptReduce(const Event& event) {
        if (view.phase != Phase::Paid || event.sku < 0 || event.sku > 1 ||
            event.count <= 0) {
            return false;
        }
        int available = view.held[0][event.sku] + view.held[1][event.sku];
        if (event.count > available) {
            return false;
        }
        int end = qty[event.sku] - reduced[event.sku];
        int begin = end - event.count;
        int remaining = event.count;
        for (int warehouse = 1; warehouse >= 0; --warehouse) {
            int released = std::min(remaining, view.held[warehouse][event.sku]);
            view.held[warehouse][event.sku] -= released;
            view.stock[warehouse][event.sku] += released;
            remaining -= released;
        }
        reduced[event.sku] += event.count;
        addClaim(piecesRefund(event.sku, begin, end));
        if (view.held[0][0] == 0 && view.held[0][1] == 0 &&
            view.held[1][0] == 0 && view.held[1][1] == 0) {
            view.phase = Phase::Closed;
            claimFreightIfEligible();
        }
        return true;
    }

    bool acceptReturn(const Event& event) {
        if (view.phase != Phase::Paid && view.phase != Phase::Closed) {
            return false;
        }
        if (event.sku < 0 || event.sku > 1 || event.count <= 0) {
            return false;
        }
        int alreadyReturned = view.returned[event.sku];
        if (event.count > view.shipped[event.sku] - alreadyReturned) {
            return false;
        }
        int end = alreadyReturned + event.count;
        view.returned[event.sku] = end;
        view.stock[0][event.sku] += event.count;
        if (view.collected) {
            addClaim(piecesRefund(event.sku, alreadyReturned, end));
        }
        claimFreightIfEligible();
        return true;
    }

    bool acceptRefundSuccess() {
        if (outstandingRefund() <= 0 || view.retryAt != -1) {
            return false;
        }
        view.refunded = view.claim;
        view.attempts = 0;
        view.retryAt = -1;
        return true;
    }

    bool acceptRefundFailure(const Event& event) {
        if (outstandingRefund() <= 0 || view.retryAt != -1) {
            return false;
        }
        if (view.attempts < 3) {
            view.retryAt = event.time + 5 * view.attempts;
        } else {
            view.retryAt = -2;
        }
        return true;
    }

    bool acceptResume() {
        if (outstandingRefund() <= 0 || view.retryAt != -2) {
            return false;
        }
        view.attempts = 1;
        view.retryAt = -1;
        return true;
    }

    bool closeIfOverdue(const Event& event) {
        if (view.phase != Phase::Waiting || event.time < deadline) {
            return false;
        }
        view.phase = Phase::Closed;
        returnAllHeld();
        return true;
    }

    bool acceptEvent(const Event& event) {
        switch (event.kind) {
        case Kind::Pay:
            return acceptPayment(event);
        case Kind::Tick:
            return acceptTick(event);
        case Kind::Ship:
            return acceptShip(event);
        case Kind::Cancel:
            return acceptCancel();
        case Kind::Return:
            return acceptReturn(event);
        case Kind::Reduce:
            return acceptReduce(event);
        case Kind::Fail:
            return acceptRefundFailure(event);
        case Kind::Success:
            return acceptRefundSuccess();
        case Kind::Resume:
            return acceptResume();
        }
        return false;
    }
};

bool hasEnoughStock(const Cart& cart) {
    for (int sku = 0; sku < 2; ++sku) {
        if (cart.stock[0][sku] + cart.stock[1][sku] < cart.qty[sku]) {
            return false;
        }
    }
    return true;
}

void reserveStock(const Cart& cart, Order& order) {
    for (int sku = 0; sku < 2; ++sku) {
        int remaining = cart.qty[sku];
        for (int warehouse = 0; warehouse < 2; ++warehouse) {
            int taken = std::min(remaining, order.view.stock[warehouse][sku]);
            order.view.stock[warehouse][sku] -= taken;
            order.view.held[warehouse][sku] += taken;
            remaining -= taken;
        }
    }
}

Order createOrder(const Cart& cart) {
    Order order;
    order.qty = cart.qty;
    order.deadline = cart.deadline;
    order.member = cart.member;
    order.view.phase = Phase::Waiting;
    order.view.result = Result::Created;
    order.view.stock = cart.stock;
    reserveStock(cart, order);

    Money total = originalTotal(cart);
    order.view.discount = bestDiscount(cart, total);
    Money net = total - order.view.discount;
    Money freeFreightThreshold = cart.member ? 6500 : 8000;
    order.view.freight = net >= freeFreightThreshold ? 0 : 500;
    order.view.due = net + order.view.freight;
    order.pieceRefunds = buildPieceRefunds(cart, net);
    return order;
}

View rejectedOrderView(const Cart& cart) {
    View view;
    view.phase = Phase::Invalid;
    view.result = Result::Rejected;
    view.stock = cart.stock;
    return view;
}

} // namespace

std::vector<View> simulate(const Cart& cart, const std::vector<Event>& events) {
    std::vector<View> snapshots;
    snapshots.reserve(events.size() + 1);

    bool valid = hasEnoughStock(cart);
    Order order;
    if (valid) {
        order = createOrder(cart);
    } else {
        order.view = rejectedOrderView(cart);
    }
    snapshots.push_back(order.view);

    std::unordered_set<int> seenIds;
    for (const Event& event : events) {
        if (!seenIds.insert(event.id).second) {
            order.view.result = Result::Duplicate;
        } else if (!valid) {
            order.view.result = Result::Ignored;
        } else {
            bool autoClosed = order.closeIfOverdue(event);
            bool accepted = order.acceptEvent(event);
            order.view.result =
                autoClosed || accepted ? Result::Accepted : Result::Ignored;
        }
        snapshots.push_back(order.view);
    }
    return snapshots;
}

} // namespace shop
