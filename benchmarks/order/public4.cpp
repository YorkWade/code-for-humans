#include "order.hpp"
#include <iostream>
using namespace shop;
using K = Kind;
int main() {
    Cart c{{1,0},{13000,1},{{{1,0},{0,0}}},true,3000,9};
    if(simulate(c,{}).front().discount!=3800) return 1;
    Cart s{{1,0},{1000,1},{{{1,0},{0,0}}},false,0,5};
    Event pay{1,1,K::Pay,0,0,1500};
    if(!simulate(s,{pay}).back().collected) return 2;
    auto a=simulate(s,{pay,{2,2,K::Reduce,0,1}}).back();
    if(a.claim!=1500||a.stock!=s.stock||a.phase!=Phase::Closed) return 3;
    if(simulate(s,{{1,5,K::Fail}}).back().phase!=Phase::Closed) return 4;
    auto member=s;
    member.member=true;
    member.price[0]=7500;
    if(simulate(member,{}).front().freight!=0) return 5;
    std::cout<<"public OK\n";
}
