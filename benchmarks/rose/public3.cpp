#include "GildedRose.h"
#include <iostream>
int quality(std::string name,int d){
    std::vector<Item> batch{{name,d,25}};
    GildedRose(batch).updateQuality();
    return batch[0].quality;
}
int main(){
    if(quality("Conjured Mana Cake",0)!=21) return 1;
    if(quality("Frozen Peas",6)!=25) return 2;
    if(quality("Frozen Peas",2)!=23||quality("Frozen Peas",0)!=21) return 3;
    if(quality("Frozen Sealed Corn",1)!=24) return 4;
    std::cout<<"public OK\n";
}
