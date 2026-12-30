#include "GildedRose.h"
#include <iostream>
#include <algorithm>
using std::string;
struct Product {string name;int initial;int category;bool enchanted=false,sealed=false,reserve=false;};
// category 0 ordinary, 1 Brie, 2 ticket, 3 legendary, 4 standard conjured, 5 cold chain.
// Define rates by consecutive days, not by parsing names in the code under test.
static int value(const Product& p,int level,int d,int q){
    int type=p.category;
    if(type==5 && level<p.initial)type=(p.name.find("Conjured ")==0)?4:0;
    if(type==3)return q;
    if(type==2 && d<=0)return 0;
    int delta=d>0?-1:-2;
    if(type==1)delta=-delta;
    if(type==2)delta=1+(d<=10)+(d<=5);
    if(type==4)delta*=2;
    if(type==5){
        const int oldRate[]={3,3,1,1,0,0,0,0};
        const int current[]={4,4,2,2,1,1,1,0};
        const int saved[]={4,2,1,1,0,0,0,0};
        int k=std::clamp(d+1,0,7);
        int rate=(level==1?oldRate:level>=5&&p.reserve?saved:current)[k];
        if(level>=4&&p.enchanted)rate*=2;
        if(level>=3&&p.sealed&&(!p.enchanted||level>=4)&&d>0)rate=std::min(rate,1);
        delta=-rate;
    }
    return std::clamp(q+delta,0,50);
}
int main(int argc,char**argv){
    if(argc!=2)return 2;
    int n=std::stoi(argv[1]);
    std::vector<Product> products{
        {"Vest",0,0},{"Aged Brie",0,1},{"Backstage passes to a TAFKAL80ETC concert",0,2},
        {"Sulfuras, Hand of Ragnaros",0,3},{"Conjured Mana Cake",0,4},{"Conjured",0,4},
        {"ConjuredX",0,0},{"Frozen",0,0},{"frozen Pie",0,0},{"Plain [Reserve]",0,0},
        {"Conjured Flour [Reserve]",0,4},{"Frozen Peas",1,5},{"Frozen Sea",1,5},
        {"Frozen Sealed Berries",1,5,false,true},{"Frozen SealedBox",1,5},
        {"Frozen Bread [Reserve]",1,5,false,false,true},{"Frozen Sealed Milk [Reserve]",1,5,false,true,true},
        {"Frozen Fish [reserve]",1,5},{"Frozen Fish [Reserve] x",1,5},
        {"Conjured Frozen Bread",4,5,true},{"Frozen Conjured Bread",1,5,true},
        {"Frozen Conjured Sealed Milk",1,5,true,true},{"Conjured Frozen Sealed Milk",4,5,true,true},
        {"Frozen Conjured Sealed Milk [Reserve]",1,5,true,true,true},{"Conjured Frozen Sealed Milk [Reserve]",4,5,true,true,true},
        {"Frozen Conjured Bread [Reserve]",1,5,true,false,true},{"Conjured Frozen Bread [Reserve]",4,5,true,false,true},
        {"Frozen ConjuredX",1,5},{"Conjured FrozenX",0,4},{"Frozen Sealed Tin [Reserve] ",1,5,false,true,false}};
    int total[2]{},bad[2]{},first=-1;
    for(int day=-3;day<=15;++day)for(int q=0;q<=50;++q){
        std::vector<Item> batch;
        std::vector<int> old,expected;
        std::vector<bool> difference,failed;
        for(const auto& p:products){
            int quality=p.category==3?80:q;
            batch.emplace_back(p.name,day,quality);
            old.push_back(quality);expected.push_back(quality);
            difference.push_back(false);failed.push_back(false);
        }
        GildedRose app(batch);
        for(int t=0;t<7;t++){
            app.updateQuality();
            for(size_t i=0;i<products.size();++i){
                const auto& p=products[i];
                old[i]=value(p,std::max(0,n-1),day-t,old[i]);
                expected[i]=value(p,n,day-t,expected[i]);
                if(old[i]!=expected[i])difference[i]=true;
                const int due=day-(p.category==3?0:t+1);
                if(i>=batch.size()||batch.size()!=products.size()||batch[i].name!=p.name||batch[i].quality!=expected[i]||batch[i].sellIn!=due){
                    failed[i]=true;
                    if(first<0){
                        first=total[0]+total[1]+int(i)+1;
                        std::cerr<<"initial "<<p.name<<" sellIn="<<day<<" q="<<q<<" after "<<t+1<<" days want "<<due<<" "<<expected[i]<<"\n";
                    }
                }
            }
        }
        for(size_t i=0;i<products.size();++i){++total[difference[i]];bad[difference[i]]+=int(failed[i]);}
    }
    std::cout<<"{\"stable\":"<<total[0]<<",\"changed\":"<<total[1]<<",\"wrongStable\":"<<bad[0]<<",\"wrongChanged\":"<<bad[1]<<",\"firstTrace\":"<<first<<"}\n";
}
