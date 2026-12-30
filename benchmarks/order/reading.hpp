#include "order.hpp"
#include <iostream>
using namespace shop;
using K=Kind;
int main(){
    Cart m{{1,0},{7500,1},{{{1,0},{0,0}}},true,0,7};
    Cart b{{2,1},{2000,3000},{{{1,1},{1,0}}},true,0,5};
    Cart c{{2,1},{5000,3000},{{{1,1},{1,0}}},true,3000,4};
    Event pay{1,1,K::Pay,0,0,6800};
    Event ship{2,2,K::Ship,0,1};
    Event cancel{3,3,K::Cancel};
    auto a=simulate(m,{}).back();
    emit(a.discount,a.freight,a.due);
    a=simulate(m,{{1,7,K::Pay,0,0,6750},{1,8,K::Success}}).back();
    emit(int(a.phase),int(a.result),a.claim);
    a=simulate(c,{{1,1,K::Pay,0,0,9200},{2,2,K::Reduce,0,1}}).back();
    emit(a.discount,a.claim,a.stock[1][0]);
    a=simulate(b,{pay,ship,cancel,{4,4,K::Success},{5,5,K::Return,0,1}}).back();
    emit(a.claim,a.refunded,a.attempts);
    a=simulate(b,{pay,{2,1,K::Reduce,0,2},{3,2,K::Fail},{4,2,K::Reduce,1,1},{5,3,K::Resume}}).back();
    emit(int(a.phase),a.claim,a.retryAt);
    a=simulate(b,{{1,1,K::Ship,0,1},{1,5,K::Cancel},{2,7,K::Pay,0,0,6799}}).back();
    emit(int(a.phase),int(a.result),a.collected);
    std::vector<Event> events{pay,ship,cancel,{4,4,K::Fail},{5,9,K::Tick},{6,9,K::Fail},{7,19,K::Tick},{8,19,K::Fail}};
    a=simulate(b,events).back();
    emit(a.claim,a.attempts,a.retryAt);
    events.push_back({9,20,K::Return,0,1});
    events.push_back({8,20,K::Resume});
    a=simulate(b,events).back();
    emit(int(a.result),a.claim,a.retryAt);
    events.push_back({10,20,K::Resume});
    events.push_back({11,21,K::Fail});
    a=simulate(b,events).back();
    emit(a.attempts,a.retryAt,a.refunded);
    a=simulate(c,{{1,1,K::Pay,0,0,9200},ship,{3,3,K::Reduce,0,1},{4,4,K::Return,0,1},{5,5,K::Cancel}}).back();
    emit(a.claim,a.stock[0][0],a.stock[1][0]);
}
