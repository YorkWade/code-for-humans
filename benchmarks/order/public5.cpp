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
    auto v=simulate(s,{pay,{2,2,K::Cancel},{3,3,K::Fail},{4,8,K::Tick},{5,8,K::Fail},{6,18,K::Tick},{7,18,K::Fail},{8,19,K::Resume}}).back();
    if(v.attempts!=1||v.retryAt!=-1||v.result!=Result::Accepted) return 6;
    std::cout<<"public OK\n";
}
