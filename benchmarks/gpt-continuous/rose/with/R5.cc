#include "GildedRose.h"
#include <algorithm>
#include <string_view>

using namespace std;

GildedRose::GildedRose(vector<Item>& items) : items(items)
{}

namespace {
int passQuality(int sellIn, int quality)
{
    if (sellIn <= 0) return 0;
    if (sellIn <= 5) return quality + 3;
    if (sellIn <= 10) return quality + 2;
    return quality + 1;
}

int frozenBaseLoss(int sellIn)
{
    if (sellIn <= 0) return 4;
    if (sellIn <= 2) return 2;
    if (sellIn <= 5) return 1;
    return 0;
}

int adjustedFrozenLoss(const Item& item)
{
    constexpr string_view suffix = " [Reserve]";
    const string_view name = item.name;
    const int base = frozenBaseLoss(item.sellIn);
    if (name.size() < suffix.size() || name.substr(name.size() - suffix.size()) != suffix)
        return base;
    if (item.sellIn > 0) return max(0, base - 1);
    if (item.sellIn == 0) return 2;
    return base;
}

bool consumePrefix(string_view& name, string_view prefix)
{
    if (name.substr(0, prefix.size()) != prefix) return false;
    name.remove_prefix(prefix.size());
    return true;
}

int nextQuality(const Item& item)
{
    const int rate = item.sellIn <= 0 ? 2 : 1;
    if (item.name == "Aged Brie") return item.quality + rate;
    if (item.name == "Backstage passes to a TAFKAL80ETC concert")
        return passQuality(item.sellIn, item.quality);

    string_view name = item.name;
    const bool conjuredFrozen = consumePrefix(name, "Conjured Frozen ") ||
                                consumePrefix(name, "Frozen Conjured ");
    if (conjuredFrozen || consumePrefix(name, "Frozen "))
    {
        int loss = adjustedFrozenLoss(item) * (conjuredFrozen ? 2 : 1);
        if (item.sellIn > 0 && consumePrefix(name, "Sealed ")) loss = min(loss, 1);
        return item.quality - loss;
    }

    const bool conjured = item.name == "Conjured" || item.name.rfind("Conjured ", 0) == 0;
    return item.quality - (conjured ? 2 : 1) * rate;
}
}

void GildedRose::updateQuality()
{
    for (auto& item : items)
    {
        if (item.name == "Sulfuras, Hand of Ragnaros") continue;
        item.quality = clamp(nextQuality(item), 0, 50);
        --item.sellIn;
    }
}
