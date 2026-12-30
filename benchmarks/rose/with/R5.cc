#include "GildedRose.h"

#include <algorithm>
#include <string_view>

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

bool consumePrefix(std::string_view & name, std::string_view prefix)
{
    if (name.rfind(prefix, 0) != 0)
        return false;
    name.remove_prefix(prefix.size());
    return true;
}

bool endsWith(std::string_view name, std::string_view suffix)
{
    return name.size() >= suffix.size() && name.substr(name.size() - suffix.size()) == suffix;
}

int nextQuality(const Item & item)
{
    if (item.name == "Backstage passes to a TAFKAL80ETC concert")
    {
        if (item.sellIn <= 0)
            return 0;
        return std::min(50, item.quality + backstageGain(item.sellIn));
    }

    std::string_view name = item.name;
    const bool conjuredFrozen = consumePrefix(name, "Conjured Frozen ") ||
                                consumePrefix(name, "Frozen Conjured ");
    if (conjuredFrozen || consumePrefix(name, "Frozen "))
    {
        int loss = frozenLoss(item.sellIn);
        if (endsWith(item.name, " [Reserve]"))
        {
            if (item.sellIn > 0)
                loss = std::max(0, loss - 1);
            else if (item.sellIn == 0)
                loss = 2;
        }
        if (conjuredFrozen)
            loss *= 2;
        if (item.sellIn > 0 && name.rfind("Sealed ", 0) == 0)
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
