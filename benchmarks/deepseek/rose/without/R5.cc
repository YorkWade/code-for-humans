#include "GildedRose.h"

#include <algorithm>
#include <string>

using namespace std;

GildedRose::GildedRose(vector<Item> & items) : items(items)
{}

void GildedRose::updateQuality()
{
    for (Item & item : items)
    {
        if (item.name == "Sulfuras, Hand of Ragnaros")
        {
            continue;
        }

        const int sellIn = item.sellIn;
        item.sellIn = sellIn - 1;

        const bool conjuredFrozen =
            item.name.rfind("Conjured Frozen ", 0) == 0 ||
            item.name.rfind("Frozen Conjured ", 0) == 0;
        const bool frozen = conjuredFrozen || item.name.rfind("Frozen ", 0) == 0;

        if (frozen)
        {
            const size_t prefixLength = conjuredFrozen ? 16 : 7;
            const bool sealed =
                item.name.size() >= prefixLength + 7 &&
                item.name.compare(prefixLength, 7, "Sealed ") == 0;
            const bool reserve =
                item.name.size() >= 10 &&
                item.name.compare(item.name.size() - 10, 10, " [Reserve]") == 0;

            int decrease = 0;
            if (sellIn <= 0)
            {
                decrease = 4;
            }
            else if (sellIn <= 2)
            {
                decrease = 2;
            }
            else if (sellIn <= 5)
            {
                decrease = 1;
            }
            if (reserve)
            {
                if (sellIn > 0)
                {
                    if (decrease > 0)
                    {
                        --decrease;
                    }
                }
                else if (sellIn == 0)
                {
                    decrease = 2;
                }
            }
            if (conjuredFrozen)
            {
                decrease *= 2;
            }
            if (sealed && sellIn > 0 && decrease > 1)
            {
                decrease = 1;
            }
            item.quality = max(0, item.quality - decrease);
        }
        else if (item.name == "Aged Brie")
        {
            const int increase = (item.sellIn < 0) ? 2 : 1;
            item.quality = min(50, item.quality + increase);
        }
        else if (item.name == "Backstage passes to a TAFKAL80ETC concert")
        {
            if (item.sellIn < 0)
            {
                item.quality = 0;
            }
            else
            {
                int increase = 1;
                if (sellIn <= 5)
                {
                    increase = 3;
                }
                else if (sellIn <= 10)
                {
                    increase = 2;
                }
                item.quality = min(50, item.quality + increase);
            }
        }
        else
        {
            const bool conjured =
                item.name == "Conjured" || item.name.rfind("Conjured ", 0) == 0;
            int decrease = conjured ? 2 : 1;
            if (item.sellIn < 0)
            {
                decrease *= 2;
            }
            item.quality = max(0, item.quality - decrease);
        }
    }
}
