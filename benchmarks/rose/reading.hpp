#include "GildedRose.h"
int main(){
    auto show=[](std::string name,int d,int q,int days){
        std::vector<Item> stock{{name,d,q}};
        GildedRose app(stock);
        int day1=0,day2=0;
        for(int i=1;i<=days;++i){
            app.updateQuality();
            if(i==1)day1=stock[0].quality;
            if(i==2)day2=stock[0].quality;
        }
        emit(day1,day2,stock[0].quality);
    };
    show("Frozen Peas",6,34,8);
    show("Frozen Sealed Berries",2,13,5);
    show("Frozen Conjured Berries [Reserve]",3,30,6);
    show("Conjured Frozen Sealed Fish [Reserve]",2,17,5);
    show("Conjured Frozen Bread [Reserve] ",2,30,4);
    show("Backstage passes to a TAFKAL80ETC concert",6,44,7);
    show("Frozen ConjuredX",2,20,4);
    show("Frozen Conjured Sealed Peas",1,30,4);
    show("Conjured FrozenX",1,15,4);
    show("Frozen Peas [Reserve]",0,10,3);
}
