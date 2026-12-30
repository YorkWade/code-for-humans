#include "GildedRose.h"
#include <algorithm>

GildedRose::GildedRose(std::vector<Item>& inventory) : items(inventory) {}

void GildedRose::updateQuality() {
    for (auto& item : items) {
        if (item.name == "Sulfuras, Hand of Ragnaros") continue;
        const int days = item.sellIn--;
        const int rate = days <= 0 ? 2 : 1;
        if (item.name == "Aged Brie") {
            item.quality = std::min(50, item.quality + rate);
        } else if (item.name == "Backstage passes to a TAFKAL80ETC concert") {
            const int gain = days <= 5 ? 3 : days <= 10 ? 2 : 1;
            item.quality = days <= 0 ? 0 : std::min(50, item.quality + gain);
        } else if (item.name.find("Frozen ") == 0) {
            int loss = days > 5 ? 0 : days > 2 ? 1 : days > 0 ? 2 : 4;
            if (days > 0 && item.name.find("Frozen Sealed ") == 0)
                loss = std::min(loss, 1);
            item.quality = std::max(0, item.quality - loss);
        } else {
            const bool conjured = item.name == "Conjured" || item.name.find("Conjured ") == 0;
            item.quality = std::max(0, item.quality - rate * (conjured ? 2 : 1));
        }
    }
}
