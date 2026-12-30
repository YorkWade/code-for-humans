#include "GildedRose.h"

#include <algorithm>

namespace
{
int backstageGain(int daysUntilConcert)
{
    if (daysUntilConcert <= 5)
        return 3;
    if (daysUntilConcert <= 10)
        return 2;
    return 1;
}

int frozenLoss(int sellIn)
{
    if (sellIn <= 0)
        return 4;
    if (sellIn <= 2)
        return 2;
    if (sellIn <= 5)
        return 1;
    return 0;
}

int nextQuality(const Item & item)
{
    if (item.name == "Backstage passes to a TAFKAL80ETC concert")
    {
        if (item.sellIn <= 0)
            return 0;
        return std::min(50, item.quality + backstageGain(item.sellIn));
    }

    if (item.name.rfind("Frozen ", 0) == 0)
    {
        int loss = frozenLoss(item.sellIn);
        if (item.sellIn > 0 && item.name.rfind("Frozen Sealed ", 0) == 0)
            loss = std::min(1, loss);
        return std::max(0, item.quality - loss);
    }

    const int dailyRate = item.sellIn <= 0 ? 2 : 1;
    if (item.name == "Aged Brie")
        return std::min(50, item.quality + dailyRate);

    const bool conjured = item.name == "Conjured" || item.name.rfind("Conjured ", 0) == 0;
    const int loss = conjured ? 2 * dailyRate : dailyRate;
    return std::max(0, item.quality - loss);
}
}

GildedRose::GildedRose(std::vector<Item> & items) : items(items)
{}

void GildedRose::updateQuality()
{
    for (Item & item : items)
    {
        if (item.name == "Sulfuras, Hand of Ragnaros")
            continue;

        item.quality = nextQuality(item);
        --item.sellIn;
    }
}
