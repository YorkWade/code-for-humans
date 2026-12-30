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
};

FrozenInfo frozenInfo(const string& name) {
    if (startsWith(name, "Conjured Frozen ")) {
        return {true, true, startsWith(name, "Conjured Frozen Sealed ")};
    }
    if (startsWith(name, "Frozen Conjured ")) {
        return {true, true, startsWith(name, "Frozen Conjured Sealed ")};
    }
    if (startsWith(name, "Frozen ")) {
        return {true, false, startsWith(name, "Frozen Sealed ")};
    }
    return {false, false, false};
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

void updateFrozen(Item& item, bool conjured, bool sealed) {
    int sellInBefore = item.sellIn;
    int decrease = 0;
    if (sellInBefore <= 0) {
        decrease = 4;
    } else if (sellInBefore <= 2) {
        decrease = 2;
    } else if (sellInBefore <= 5) {
        decrease = 1;
    }
    if (conjured) {
        decrease *= 2;
    }
    if (sealed && sellInBefore > 0) {
        decrease = min(decrease, 1);
    }
    item.quality = max(0, item.quality - decrease);
    item.sellIn--;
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
    FrozenInfo frozen = frozenInfo(item.name);
    if (frozen.frozen) {
        updateFrozen(item, frozen.conjured, frozen.sealed);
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
