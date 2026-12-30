#include "GildedRose.h"

#include <algorithm>
#include <string_view>

namespace
{
bool stripPrefix(std::string_view& name, std::string_view prefix)
{
    if (name.substr(0, prefix.size()) != prefix)
        return false;
    name.remove_prefix(prefix.size());
    return true;
}

bool endsWith(std::string_view name, std::string_view suffix)
{
    return name.size() >= suffix.size() && name.substr(name.size() - suffix.size()) == suffix;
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

    std::string_view name = item.name;
    const bool conjuredFrozen = stripPrefix(name, "Conjured Frozen ") ||
                                stripPrefix(name, "Frozen Conjured ");
    if (conjuredFrozen || stripPrefix(name, "Frozen "))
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
            loss = std::min(loss, 1);
        return item.quality - loss;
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
