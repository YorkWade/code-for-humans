#pragma once
#include "order.hpp"
#include <algorithm>
#include <set>
#include <cassert>
#include <numeric>
namespace reference {
using namespace shop;
using K=Kind;
constexpr K reduce=static_cast<K>(7);
struct Unit {int sku, warehouse; Money price; enum State {Held,Sent,Returned,Released} state;};
inline std::vector<View> expected(const Cart& c,const std::vector<Event>& events,int mode) {
    View v;
    v.stock=c.stock;
    v.result=Result::Rejected;
    std::vector<Unit> items;
    bool fits=true;
    for (int i:{0,1}) if(c.qty[i]>c.stock[0][i]+c.stock[1][i])fits=false;
    if(fits){
        v.phase=Phase::Waiting; v.result=Result::Created;
        Money g=std::inner_product(c.price.begin(),c.price.end(),c.qty.begin(),0LL);
        Money saving=std::max({c.member?g/10:0,g>=10000?1500LL:0LL,g>=5000?Money(c.coupon):0LL});
        if(mode>=1 && c.member && g>=12000 && c.coupon>0) {
            Money cut=std::min(g,Money(c.coupon));
            saving=std::max(saving,cut+(g-cut)*8/100);
        }
        v.discount=std::min(g,saving);
        Money net=g-v.discount;
        v.freight=net>=(mode>=4 && c.member?6500:8000)?0:500;
        v.due=net+v.freight;
        Money x=0;
        for(int i:{0,1})for(int n=0;n<c.qty[i];++n){
            int w=v.stock[0][i]?0:1;
            --v.stock[w][i]; ++v.held[w][i];
            auto prev=x*net/g;
            x+=c.price[i];
            items.push_back({i,w,x*net/g-prev,Unit::Held});
        }
    }
    std::vector<View> ans{v};
    std::set<int> seen;
    auto release=[&](Unit& u){
        ++v.stock[u.warehouse][u.sku]; --v.held[u.warehouse][u.sku]; u.state=Unit::Released;
    };
    auto close=[&](){for(auto& u:items) if(u.state==Unit::Held)release(u);v.phase=Phase::Closed;};
    for(auto e:events) {
        if(!seen.insert(e.id).second) {v.result=Result::Duplicate;ans.push_back(v);continue;}
        v.result=Result::Ignored;
        if(!fits){ans.push_back(v);continue;}
        bool ok=false;
        if(mode>=3 && v.phase==Phase::Waiting && e.time>=c.deadline){close();ok=true;}
        if(e.kind==K::Pay && !v.collected && v.due==e.cents){
            ok=true; v.collected=true; if(v.phase==Phase::Waiting)v.phase=Phase::Paid;
        }else if((e.kind==K::Cancel && v.phase!=Phase::Closed) ||
                 (e.kind==K::Tick && v.phase==Phase::Waiting && e.time>=c.deadline)){
            close();ok=true;
        }else if(e.kind==K::Ship || e.kind==K::Return || (mode>=2 && e.kind==reduce)){
            bool ret=e.kind==K::Return;
            std::vector<Unit*> eligible;
            for(auto& u:items)if(u.sku==e.sku && u.state==(ret?Unit::Sent:Unit::Held))eligible.push_back(&u);
            if((ret||v.phase==Phase::Paid)&&e.count>0&&e.count<=int(eligible.size())){
                ok=true;
                if(e.kind==reduce)std::reverse(eligible.begin(),eligible.end());
                for(int n=0;n<e.count;++n){
                    auto& u=*eligible[n];
                    if(ret){u.state=Unit::Returned;++v.returned[u.sku];++v.stock[0][u.sku];}
                    else if(e.kind==reduce)release(u);
                    else {u.state=Unit::Sent;--v.held[u.warehouse][u.sku];++v.shipped[u.sku];}
                }
                if(e.kind==reduce && std::none_of(items.begin(),items.end(),[](auto u){return u.state==Unit::Held;}))close();
            }
        }else if(v.claim>v.refunded){
            if(mode>=5 && e.kind==static_cast<K>(8) && v.retryAt==-2){v.attempts=1;v.retryAt=-1;ok=true;}
            else if(e.kind==K::Tick && v.retryAt>=0 && e.time>=v.retryAt){++v.attempts;v.retryAt=-1;ok=true;}
            else if(v.retryAt==-1 && e.kind==K::Success){v.refunded=v.claim;v.attempts=0;ok=true;}
            else if(v.retryAt==-1 && e.kind==K::Fail){v.retryAt=v.attempts==3?-2:e.time+5*v.attempts;ok=true;}
        }
        if(ok)v.result=Result::Accepted;
        if(v.collected){
            v.claim=(v.phase==Phase::Closed && (v.shipped==Pair{}||(mode>=4 && c.member && v.shipped==v.returned)))?v.freight:0;
            for(auto u:items)if(u.state==Unit::Released||u.state==Unit::Returned)v.claim+=u.price;
            if(v.claim>v.refunded&&!v.attempts){v.attempts=1;v.retryAt=-1;}
        }
        assert(v.claim>=v.refunded && v.claim<=v.due);
        for(int s:{0,1}){
            assert(v.stock[0][s]+v.stock[1][s]+v.held[0][s]+v.held[1][s]+v.shipped[s]-v.returned[s]==c.stock[0][s]+c.stock[1][s]);
        }
        ans.push_back(v);
    }
    return ans;
}
}
