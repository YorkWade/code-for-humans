#include "GildedRose.h"
#include <algorithm>
#include <string_view>

namespace {
bool stripPrefix(std::string_view& name, std::string_view prefix) {
    if (name.substr(0, prefix.size()) != prefix) return false;
    name.remove_prefix(prefix.size());
    return true;
}

int dailyLoss(std::string_view name, int days) {
    const auto fullName = name;
    const bool magicFrozen = stripPrefix(name, "Conjured Frozen ") ||
                             stripPrefix(name, "Frozen Conjured ");
    if (magicFrozen || stripPrefix(name, "Frozen ")) {
        int loss = days > 5 ? 0 : days > 2 ? 1 : days > 0 ? 2 : 4;
        constexpr std::string_view reserve = " [Reserve]";
        if (fullName.size() >= reserve.size() &&
            fullName.substr(fullName.size() - reserve.size()) == reserve) {
            if (days > 0) loss = std::max(0, loss - 1);
            else if (days == 0) loss = 2;
        }
        if (magicFrozen) loss *= 2;
        if (days > 0 && stripPrefix(name, "Sealed ")) loss = std::min(loss, 1);
        return loss;
    }
    const bool conjured = name == "Conjured" || stripPrefix(name, "Conjured ");
    return (days <= 0 ? 2 : 1) * (conjured ? 2 : 1);
}
}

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
        } else {
            item.quality = std::max(0, item.quality - dailyLoss(item.name, days));
        }
    }
}
