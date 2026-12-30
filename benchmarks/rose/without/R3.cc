#include "GildedRose.h"

#include <algorithm>

namespace
{
int nextQuality(const Item& item)
{
    if (item.name == "Backstage passes to a TAFKAL80ETC concert")
    {
        if (item.sellIn <= 0)
            return 0;
        if (item.sellIn <= 5)
            return item.quality + 3;
        if (item.sellIn <= 10)
            return item.quality + 2;
        return item.quality + 1;
    }

    if (item.name.rfind("Frozen ", 0) == 0)
    {
        if (item.sellIn <= 0)
            return item.quality - 4;
        if (item.sellIn <= 2 && item.name.rfind("Frozen Sealed ", 0) != 0)
            return item.quality - 2;
        if (item.sellIn <= 5)
            return item.quality - 1;
        return item.quality;
    }

    const int dailyRate = item.sellIn <= 0 ? 2 : 1;
    if (item.name == "Aged Brie")
        return item.quality + dailyRate;

    const bool conjured = item.name == "Conjured" || item.name.rfind("Conjured ", 0) == 0;
    return item.quality - dailyRate * (conjured ? 2 : 1);
}
}

GildedRose::GildedRose(std::vector<Item>& items) : items(items)
{}

void GildedRose::updateQuality()
{
    for (auto& item : items)
    {
        if (item.name == "Sulfuras, Hand of Ragnaros")
            continue;

        item.quality = std::clamp(nextQuality(item), 0, 50);
        --item.sellIn;
    }
}
