#include "GildedRose.h"

#include <algorithm>

using namespace std;

namespace {

const char* const kAgedBrie = "Aged Brie";
const char* const kBackstage =
    "Backstage passes to a TAFKAL80ETC concert";
const char* const kSulfuras = "Sulfuras, Hand of Ragnaros";

bool isConjured(const string& name) {
    return name == "Conjured" || name.rfind("Conjured ", 0) == 0;
}

bool isFrozen(const string& name) {
    return name.rfind("Frozen ", 0) == 0;
}

bool isFrozenSealed(const string& name) {
    return name.rfind("Frozen Sealed ", 0) == 0;
}

void updateFrozen(Item& item) {
    int decrease = 0;
    if (item.sellIn <= 0) {
        decrease = 4;
    } else if (item.sellIn <= 2) {
        decrease = 2;
    } else if (item.sellIn <= 5) {
        decrease = 1;
    }
    if (isFrozenSealed(item.name) && item.sellIn > 0) {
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
    if (isFrozen(item.name)) {
        updateFrozen(item);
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
