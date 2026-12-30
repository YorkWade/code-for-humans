#include "GildedRose.h"

#include <algorithm>

using namespace std;

namespace {

const char* const kAgedBrie = "Aged Brie";
const char* const kBackstage =
    "Backstage passes to a TAFKAL80ETC concert";
const char* const kSulfuras = "Sulfuras, Hand of Ragnaros";

bool startsWith(const string& name, const char* prefix) {
    return name.rfind(prefix, 0) == 0;
}

bool isConjured(const string& name) {
    return name == "Conjured" || startsWith(name, "Conjured ");
}

struct FrozenInfo {
    bool frozen;
    bool conjured;
    bool sealed;
    bool reserve;
};

FrozenInfo frozenInfo(const string& name) {
    const char* prefix = nullptr;
    bool conjured = false;
    if (startsWith(name, "Conjured Frozen ")) {
        prefix = "Conjured Frozen ";
        conjured = true;
    } else if (startsWith(name, "Frozen Conjured ")) {
        prefix = "Frozen Conjured ";
        conjured = true;
    } else if (startsWith(name, "Frozen ")) {
        prefix = "Frozen ";
    }
    if (prefix == nullptr) {
        return FrozenInfo{false, false, false, false};
    }
    const string::size_type prefixLength = string(prefix).size();
    const bool sealed =
        name.compare(prefixLength, sizeof("Sealed ") - 1, "Sealed ") == 0;
    const string suffix = " [Reserve]";
    const bool reserve =
        name.size() >= suffix.size() &&
        name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
    return FrozenInfo{true, conjured, sealed, reserve};
}

void updateFrozen(Item& item, bool conjured, bool sealed, bool reserve) {
    const int sellIn = item.sellIn;
    int decrease = 0;
    if (sellIn <= 0) {
        decrease = 4;
    } else if (sellIn <= 2) {
        decrease = 2;
    } else if (sellIn <= 5) {
        decrease = 1;
    }
    if (reserve) {
        if (sellIn > 0) {
            decrease = max(0, decrease - 1);
        } else if (sellIn == 0) {
            decrease = 2;
        }
    }
    if (conjured) {
        decrease *= 2;
    }
    if (sealed && sellIn > 0) {
        decrease = min(decrease, 1);
    }
    item.quality = max(0, item.quality - decrease);
    item.sellIn--;
}

void updateOrdinary(Item& item, bool conjured) {
    int decrease = conjured ? 2 : 1;
    item.sellIn--;
    if (item.sellIn < 0) {
        decrease *= 2;
    }
    item.quality = max(0, item.quality - decrease);
}

void updateAgedBrie(Item& item) {
    item.sellIn--;
    int increase = item.sellIn < 0 ? 2 : 1;
    item.quality = min(50, item.quality + increase);
}

void updateBackstagePass(Item& item) {
    int increase = 1;
    if (item.sellIn < 11) {
        increase++;
    }
    if (item.sellIn < 6) {
        increase++;
    }
    item.quality = min(50, item.quality + increase);
    item.sellIn--;
    if (item.sellIn < 0) {
        item.quality = 0;
    }
}

void updateItem(Item& item) {
    if (item.name == kSulfuras) {
        return;
    }
    if (item.name == kAgedBrie) {
        updateAgedBrie(item);
        return;
    }
    if (item.name == kBackstage) {
        updateBackstagePass(item);
        return;
    }
    const FrozenInfo frozen = frozenInfo(item.name);
    if (frozen.frozen) {
        updateFrozen(item, frozen.conjured, frozen.sealed, frozen.reserve);
        return;
    }
    updateOrdinary(item, isConjured(item.name));
}

} // namespace

GildedRose::GildedRose(vector<Item>& items) : items(items)
{
}

void GildedRose::updateQuality()
{
    for (Item& item : items) {
        updateItem(item);
    }
}
