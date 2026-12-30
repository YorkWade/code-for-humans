#include "order.hpp"

#include <algorithm>
#include <unordered_set>
#include <vector>

namespace shop {

std::vector<View> simulate(const Cart& cart, const std::vector<Event>& events) {
    View state;
    state.stock = cart.stock;
    Pair cancelled{};
    bool freightIncluded = false;

    std::vector<std::vector<Money>> itemPrefix(2);
    Money goods = 0;
    for (int sku = 0; sku < 2; ++sku) {
        goods += static_cast<Money>(cart.qty[sku]) * cart.price[sku];
    }

    bool enough = true;
    for (int sku = 0; sku < 2; ++sku) {
        if (cart.stock[0][sku] + cart.stock[1][sku] < cart.qty[sku]) {
            enough = false;
        }
    }

    if (!enough) {
        state.phase = Phase::Invalid;
        state.result = Result::Rejected;
    } else {
        state.phase = Phase::Waiting;
        state.result = Result::Created;

        for (int sku = 0; sku < 2; ++sku) {
            int need = cart.qty[sku];
            for (int wh = 0; wh < 2 && need > 0; ++wh) {
                const int take = std::min(need, state.stock[wh][sku]);
                state.stock[wh][sku] -= take;
                state.held[wh][sku] += take;
                need -= take;
            }
        }

        Money discount = 0;
        if (cart.member) {
            discount = std::max(discount, goods / 10);
        }
        if (goods >= 10000) {
            discount = std::max(discount, static_cast<Money>(1500));
        }
        if (goods >= 5000) {
            discount = std::max(discount, static_cast<Money>(cart.coupon));
        }
        if (cart.member && goods >= 12000 && cart.coupon > 0) {
            const Money couponPart = std::min(static_cast<Money>(cart.coupon), goods);
            const Money combined = couponPart + (goods - couponPart) * 8 / 100;
            discount = std::max(discount, combined);
        }
        discount = std::min(discount, goods);

        const Money net = goods - discount;
        const Money freight = (net >= (cart.member ? 6500 : 8000)) ? 0 : 500;
        const Money due = net + freight;

        state.discount = discount;
        state.freight = freight;
        state.due = due;

        for (int sku = 0; sku < 2; ++sku) {
            itemPrefix[sku].assign(static_cast<std::size_t>(cart.qty[sku] + 1), 0);
        }
        Money prefixPrice = 0;
        for (int sku = 0; sku < 2; ++sku) {
            for (int i = 0; i < cart.qty[sku]; ++i) {
                const Money before = (net * prefixPrice) / goods;
                prefixPrice += cart.price[sku];
                const Money after = (net * prefixPrice) / goods;
                itemPrefix[sku][static_cast<std::size_t>(i + 1)] =
                    itemPrefix[sku][static_cast<std::size_t>(i)] + (after - before);
            }
        }
    }

    std::vector<View> snapshots;
    snapshots.reserve(events.size() + 1);
    snapshots.push_back(state);

    std::unordered_set<int> seen;
    seen.reserve(events.size() * 2 + 1);

    for (const Event& event : events) {
        if (!seen.insert(event.id).second) {
            View duplicate = state;
            duplicate.result = Result::Duplicate;
            snapshots.push_back(duplicate);
            continue;
        }

        if (state.phase == Phase::Invalid) {
            state.result = Result::Ignored;
            snapshots.push_back(state);
            continue;
        }

        const Money oldDifference = state.claim - state.refunded;
        bool accepted = false;

        auto returnAllHeld = [&state]() {
            for (int wh = 0; wh < 2; ++wh) {
                for (int sku = 0; sku < 2; ++sku) {
                    state.stock[wh][sku] += state.held[wh][sku];
                    state.held[wh][sku] = 0;
                }
            }
        };
        auto applyFreightRefund = [&]() {
            if (freightIncluded || !state.collected || state.phase != Phase::Closed) {
                return;
            }
            const bool allShippedReturned =
                state.shipped[0] == state.returned[0] &&
                state.shipped[1] == state.returned[1];
            const bool neverShipped = state.shipped[0] == 0 && state.shipped[1] == 0;
            if (cart.member ? allShippedReturned : neverShipped) {
                state.claim += state.freight;
                freightIncluded = true;
            }
        };

        bool autoClosed = false;
        if (state.phase == Phase::Waiting && event.time >= cart.deadline) {
            state.phase = Phase::Closed;
            returnAllHeld();
            autoClosed = true;
        }

        if (event.kind == Kind::Pay) {
            if (!state.collected && event.cents == state.due) {
                if (state.phase == Phase::Waiting) {
                    state.collected = true;
                    state.phase = Phase::Paid;
                    accepted = true;
                } else if (state.phase == Phase::Closed) {
                    state.collected = true;
                    state.claim = state.due;
                    freightIncluded = true;
                    accepted = true;
                }
            }
        } else if (event.kind == Kind::Tick) {
            bool did = false;
            if (state.phase == Phase::Waiting && event.time >= cart.deadline) {
                state.phase = Phase::Closed;
                returnAllHeld();
                did = true;
            }
            if (state.retryAt >= 0 && event.time >= state.retryAt) {
                ++state.attempts;
                state.retryAt = -1;
                did = true;
            }
            accepted = did;
        } else if (event.kind == Kind::Reduce) {
            if (state.phase == Phase::Paid && event.sku >= 0 && event.sku < 2 &&
                event.count > 0) {
                const int heldTotal = state.held[0][event.sku] + state.held[1][event.sku];
                if (event.count <= heldTotal) {
                    int remaining = event.count;
                    for (int wh = 1; wh >= 0 && remaining > 0; --wh) {
                        const int take = std::min(remaining, state.held[wh][event.sku]);
                        state.held[wh][event.sku] -= take;
                        state.stock[wh][event.sku] += take;
                        remaining -= take;
                    }
                    const int endIndex = state.shipped[event.sku] + heldTotal;
                    const int startIndex = endIndex - event.count;
                    state.claim += itemPrefix[event.sku][static_cast<std::size_t>(endIndex)] -
                                   itemPrefix[event.sku][static_cast<std::size_t>(startIndex)];
                    cancelled[event.sku] += event.count;

                    bool anyHeld = false;
                    for (int wh = 0; wh < 2; ++wh) {
                        for (int sku = 0; sku < 2; ++sku) {
                            if (state.held[wh][sku] != 0) {
                                anyHeld = true;
                            }
                        }
                    }
                    if (!anyHeld) {
                        state.phase = Phase::Closed;
                    }
                    accepted = true;
                }
            }
        } else if (event.kind == Kind::Cancel) {
            if (state.phase == Phase::Waiting || state.phase == Phase::Paid) {
                const bool wasPaid = state.collected;
                state.phase = Phase::Closed;
                returnAllHeld();
                if (wasPaid) {
                    for (int sku = 0; sku < 2; ++sku) {
                        const int endIndex = cart.qty[sku] - cancelled[sku];
                        state.claim += itemPrefix[sku][static_cast<std::size_t>(endIndex)] -
                                       itemPrefix[sku][static_cast<std::size_t>(state.shipped[sku])];
                    }
                }
                accepted = true;
            }
        } else if (event.kind == Kind::Ship) {
            if (state.phase == Phase::Paid && event.sku >= 0 && event.sku < 2 &&
                event.count > 0 &&
                event.count <= state.held[0][event.sku] + state.held[1][event.sku]) {
                int remaining = event.count;
                for (int wh = 0; wh < 2 && remaining > 0; ++wh) {
                    const int take = std::min(remaining, state.held[wh][event.sku]);
                    state.held[wh][event.sku] -= take;
                    remaining -= take;
                }
                state.shipped[event.sku] += event.count;
                accepted = true;
            }
        } else if (event.kind == Kind::Return) {
            if ((state.phase == Phase::Paid || state.phase == Phase::Closed) &&
                event.sku >= 0 && event.sku < 2 && event.count > 0 &&
                event.count <= state.shipped[event.sku] - state.returned[event.sku]) {
                const int oldReturned = state.returned[event.sku];
                const int newReturned = oldReturned + event.count;
                state.returned[event.sku] = newReturned;
                state.stock[0][event.sku] += event.count;
                if (state.collected) {
                    state.claim += itemPrefix[event.sku][static_cast<std::size_t>(newReturned)] -
                                   itemPrefix[event.sku][static_cast<std::size_t>(oldReturned)];
                }
                accepted = true;
            }
        } else if (event.kind == Kind::Success) {
            if (state.claim > state.refunded && state.retryAt == -1) {
                state.refunded = state.claim;
                state.attempts = 0;
                state.retryAt = -1;
                accepted = true;
            }
        } else if (event.kind == Kind::Fail) {
            if (state.claim > state.refunded && state.retryAt == -1) {
                if (state.attempts == 1 || state.attempts == 2) {
                    state.retryAt = event.time + 5 * state.attempts;
                    accepted = true;
                } else if (state.attempts == 3) {
                    state.retryAt = -2;
                    accepted = true;
                }
            }
        } else if (event.kind == Kind::Resume) {
            if (state.claim > state.refunded && state.retryAt == -2) {
                state.attempts = 1;
                state.retryAt = -1;
                accepted = true;
            }
        }

        if (accepted || autoClosed) {
            applyFreightRefund();
            const Money newDifference = state.claim - state.refunded;
            if (oldDifference <= 0 && newDifference > 0) {
                state.attempts = 1;
                state.retryAt = -1;
            }
            state.result = Result::Accepted;
        } else {
            state.result = Result::Ignored;
        }

        snapshots.push_back(state);
    }

    return snapshots;
}

}  // namespace shop
