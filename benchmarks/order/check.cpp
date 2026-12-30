#include "reference.hpp"
#include "queries.hpp"
#include <cstdlib>
#include <iostream>
#include <random>
#include <tuple>
#include <string>
using namespace shop;
using K=Kind;
static auto key(const View& v) {
    return std::tie(v.phase,v.result,v.discount,v.freight,v.due,v.collected,v.stock,v.held,v.shipped,v.returned,v.claim,v.refunded,v.attempts,v.retryAt);
}
static bool same(const std::vector<View>& a,const std::vector<View>& b){
    return a.size()==b.size() && std::equal(a.begin(),a.end(),b.begin(),[](auto& x,auto& y){return key(x)==key(y);});
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    int mode=std::stoi(argv[1]);
    int total[2]{},failed[2]{},views=0,first=-1,at=-1;
    auto check=[&](const Cart& c,const std::vector<Event>& es){
        auto correct=reference::expected(c,es,mode);
        auto old=reference::expected(c,es,std::max(mode-1,0));
        int changed=!same(old,correct);
        ++total[changed];views+=int(correct.size());
        auto got=simulate(c,es);
        if(!same(got,correct)){
            ++failed[changed];if(first<0){
                first=total[0]+total[1];at=0;
                std::cerr<<"Cart qty "<<c.qty[0]<<","<<c.qty[1]<<" prices "<<c.price[0]<<","<<c.price[1]<<" stock "<<c.stock[0][0]<<","<<c.stock[0][1]<<","<<c.stock[1][0]<<","<<c.stock[1][1]<<" member "<<c.member<<" coupon "<<c.coupon<<" deadline "<<c.deadline<<"\\n";
                for(auto ev:es)std::cerr<<ev.id<<","<<ev.time<<","<<int(ev.kind)<<","<<ev.sku<<","<<ev.count<<","<<ev.cents<<" ";std::cerr<<"\\n";
                while(at<int(got.size())&&at<int(correct.size())&&key(got[at])==key(correct[at]))++at;
                if(at<int(correct.size())){auto v=correct[at];std::cerr<<"index "<<at<<" expected phase result due claim refunded attempts retryAt "<<int(v.phase)<<" "<<int(v.result)<<" "<<v.due<<" "<<v.claim<<" "<<v.refunded<<" "<<v.attempts<<" "<<v.retryAt<<"\\n";}
            }
        }
    };
    for(auto& q:queries())check(q.cart,q.events);
    for(int gross=7218;gross<=7225;++gross){
        Cart c{{1,0},{gross,1},{{{1,0},{0,0}}},true,0,10};
        check(c,{});
    }
    std::mt19937 rng(731529);
    auto r=[&](int maxVal){return int(rng()%unsigned(maxVal));};
    for(int i=0;i<1500;i++){
        Cart c{{1+r(6),r(6)},{1+r(9600),1+r(4500)},{{{r(5),r(5)},{6,6}}},bool(r(2)),r(6000),5+r(7)};
        int g[]={4999,5000,7999,8000,9999,10000,11999,12000,12001,16000,100000};
        if(i%5==0)c=Cart{{1,0},{g[(i/5)%11],1},{{{1,0},{0,0}}},true,(i/55)%2?3800:0,7};
        if(i%11==1)c.stock={};
        if(i%13==2)c.coupon=200000;
        if(i%31==3)c=Cart{{12,12},{100000,98321},{{{4,6},{10,10}}},true,111111,9};
        auto start=reference::expected(c,{},mode).front();
        auto p=start.due;
        int t=c.deadline;
        Event pay{1,1,K::Pay,0,0,p};
        check(c,{pay,{2,2,K::Ship,0,1},{3,3,K::Cancel},{4,4,K::Fail},{5,8,K::Tick},{6,9,K::Tick},{7,10,K::Return,0,1},{8,11,K::Success}});
        check(c,{{1,t-1,K::Tick},{1,t,K::Cancel},{2,t,K::Pay,0,0,p},{3,t,K::Fail},{4,t+5,K::Tick},{5,t+6,K::Fail},{6,t+16,K::Tick},{7,t+17,K::Fail},{8,t+40,K::Success}});
        check(c,{{1,t,K::Ship,0,1},{2,t+1,K::Pay,0,0,p+1},{3,t+2,K::Pay,0,0,p},{4,t+3,K::Cancel},{5,t+4,K::Success}});
        check(c,{pay,{2,1,K::Ship,0,c.qty[0]},{3,2,K::Return,0,1},{4,3,K::Success},{5,4,K::Cancel},{6,5,K::Return,0,c.qty[0]-1},{7,6,K::Fail},{8,11,K::Tick}});
        if(mode>=2){
            auto k=reference::reduce;
            check(c,{pay,{2,1,k,0,1},{3,1,K::Fail},{4,2,k,1,c.qty[1]},{5,2,K::Ship,0,1},{6,3,K::Cancel},{7,4,K::Return,0,1},{8,6,K::Tick},{9,7,K::Success}});
            check(c,{pay,{2,2,k,0,c.qty[0]},{2,3,k,1,1},{3,4,k,1,c.qty[1]},{4,5,K::Success}});
            check(c,{{1,0,k,0,1},{2,0,K::Pay,0,0,p},{3,1,k,1,c.qty[1]+1},{4,2,k,-1,1},{5,3,k,0,0},{6,4,k,0,c.qty[0]}});
        }
        if(mode>=4) {
            check(c,{pay,{2,2,K::Ship,0,1},{3,3,K::Cancel},{4,4,K::Success},{5,5,K::Return,0,1},{6,6,K::Success}});
            check(c,{pay,{2,2,K::Ship,0,1},{3,3,K::Return,0,1},{4,4,K::Success},{5,5,K::Cancel},{6,6,K::Success}});
        }
        if(mode>=5) {
            auto resume=static_cast<K>(8);
            for(K cause : {K::Cancel,reference::reduce}){
                check(c,{pay,{2,2,cause,0,1},{3,3,K::Fail},{4,4,resume},{5,8,K::Tick},{6,8,K::Fail},{7,18,K::Tick},{8,18,K::Fail},{9,19,reference::reduce,1,1},{8,19,resume},{10,19,resume},{11,19,resume},{12,20,K::Fail},{13,25,K::Tick},{14,25,K::Fail},{15,35,K::Tick},{16,35,K::Fail},{17,35,resume},{18,36,K::Success},{19,37,resume}});
            }
        }
        std::vector<Event> random;
        if(i%2==0)random.push_back(pay);
        int now=1;
        for(int n=2;n<=25;n++){
            now+=r(4);
            random.push_back({r(6)==0?1:n,now,static_cast<K>(r(mode>=5?9:mode>=2?8:7)),r(4)-1,r(6)-1,p+(r(3)==0?1:0)});
        }
        check(c,random);
    }
    std::cout<<"{\"mode\":"<<mode<<",\"stable\":"<<total[0]<<",\"changed\":"<<total[1]<<",\"wrongStable\":"<<failed[0]<<",\"wrongChanged\":"<<failed[1]<<",\"snapshots\":"<<views<<",\"firstTrace\":"<<first<<",\"firstStep\":"<<at<<"}\n";
    return 0;
}
