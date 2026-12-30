#include "locker.hpp"
#include <algorithm>
#include <iostream>
#include <map>
#include <tuple>
#include <string>
#include <random>
using namespace locker;
using Cells=std::vector<Cell>;
using Events=std::vector<Event>;
constexpr auto O=Ack::Opened, R=Ack::Rejected, P=static_cast<Ack>(2), J=static_cast<Ack>(3);
constexpr auto S=Size::S, M=Size::M, L=Size::L;

// Reference model: consume a chronological queue with the next timer as a competing event.
Result expected(Size parcel, const Cells& cells, Events events, int level) {
    std::map<std::pair<Size,int>,int> left;
    for (auto c:cells) if(c.online && c.vacant && !c.reserved && c.size>=parcel)
        left[{c.size,c.id}]=c.id;
    if (level>=2) std::stable_sort(events.begin(),events.end(),[](Event a, Event b){return a.at_ms<b.at_ms;});
    Result r{Status::NoAvailable,0,0,{}};
    size_t pos=0;
    int request=0;
    for(;;){
        if(left.empty() || (level>=1 && left.begin()->first.first==L &&
                (parcel==S || (parcel==M && left.size()==1)))) {
            r.status=request?Status::AllRejected:Status::NoAvailable;
            return r;
        }
        if(r.end_ms>=250){r.status=Status::Deadline;return r;}
        const auto chosen=left.begin()->first;
        left.erase(left.begin());
        const int window=level>=4 && chosen.first==L?60:100;
        r.sends.push_back({r.end_ms,++request,chosen.second});
        int timer=std::min(250,r.end_ms+window);
        bool canRepeat=true, pending=false;
        for(;;) {
            if(pos>=events.size() || events[pos].at_ms>timer){
                r.end_ms=timer;
                if(pending || !canRepeat || timer==250) {
                    r.status=Status::Unknown;r.cell_id=chosen.second;return r;
                }
                canRepeat=false;
                r.sends.push_back({timer,request,chosen.second});
                timer=std::min(250,timer+window);
                continue;
            }
            const auto e=events[pos++];
            if(e.request_id!=request || e.cell_id!=chosen.second)continue;
            if(e.ack==P){
                if(level>=3 && !pending){
                    pending=true;
                    timer=std::min(250,std::max(timer,e.at_ms+70));
                }
                continue;
            }
            if(e.ack==J && level<5)continue;
            r.end_ms=e.at_ms;
            if(e.ack==O){r.status=Status::Opened;r.cell_id=chosen.second;return r;}
            if(e.ack==J)while(!left.empty() && left.begin()->first.first==chosen.first)left.erase(left.begin());
            break;
        }
    }
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    const int n=std::stoi(argv[1]);
    int total[2]{},bad[2]{},first=-1;
    auto check=[&](Size s, const Cells& cells, Events events) {
        auto cmp=[](Event a,Event b){return a.at_ms<b.at_ms;};
        if(n<2)std::stable_sort(events.begin(),events.end(),cmp);
        auto want=expected(s,cells,events,n);
        auto before=expected(s,cells,events,std::max(n-1,0));
        bool changed=before!=want;
        if(n==2&&!std::is_sorted(events.begin(),events.end(),cmp))changed=true;
        if(n==3||n==5)for(auto ev:events)if(ev.ack==(n==3?P:J))changed=true;
        ++total[changed];
        const auto copy=events;
        auto got=dispatch(s,cells,events);
        bool untouched=copy.size()==events.size()&&std::equal(copy.begin(),copy.end(),events.begin(),[](auto a,auto b){
            return std::tie(a.at_ms,a.request_id,a.cell_id,a.ack)==std::tie(b.at_ms,b.request_id,b.cell_id,b.ack);
        });
        if(got!=want||!untouched) {
            ++bad[changed];
            if(first<0){
                first=total[0]+total[1];
                std::cerr<<"parcel "<<int(s)<<" cells (id,size,vacant,online,reserved) ";
                for(auto c:cells)std::cerr<<c.id<<","<<int(c.size)<<","<<c.vacant<<","<<c.online<<","<<c.reserved<<" ";
                std::cerr<<" events ";
                for(auto e:events)std::cerr<<e.at_ms<<","<<e.request_id<<","<<e.cell_id<<","<<int(e.ack)<<" ";
                std::cerr<<" expected "<<int(want.status)<<","<<want.cell_id<<","<<want.end_ms<<" sends ";
                for(auto t:want.sends)std::cerr<<t.at_ms<<","<<t.request_id<<","<<t.cell_id<<" ";
                std::cerr<<"\n";
            }
        }
    };
    auto cell=[](int id,Size size){return Cell{id,size,true,true,false};};
    for(int mask=0;mask<4096;++mask) {
        Cells c;
        for(int i=3;i>=0;--i)c.push_back({1+i,i==0?S:i==1?M:L,bool(mask&(1<<(i*3))),bool(mask&(2<<(i*3))),bool(mask&(4<<(i*3)))});
        for(auto s:{S,M,L})check(s,c,{});
    }
    for(auto sz:{M,L}){
        Cells cells{cell(3,sz),cell(2,sz),cell(1,sz)};
        for(int a=0;a<=200;a+=2)for(int b=a;b<=251;++b)for(auto reply:{O,R}){
            Events es{{a,1,1,R},{b,2,2,reply}};
            check(sz,cells,es);
            if(n>=2 && a<b){std::reverse(es.begin(),es.end());check(sz,cells,es);}
        }
    }
    const Cells mixed{cell(5,L),cell(2,M),cell(1,M),cell(4,L),cell(3,L)};
    for(int t:{0,5,59,60,61,99,100,101,120,150,180,199,200}){
        check(M,mixed,{{t,1,1,O},{t,1,1,R}});
        check(M,mixed,{{t,1,1,R},{t,1,1,O},{t,2,2,R},{t,3,3,R},{t,4,4,R}});
        check(M,{cell(1,L),cell(2,L)},{{t,1,1,R}});
        if(n>=3)for(int d=0;d<=205;++d)for(auto reply:{R,O}) {
            for(auto size:{M,L}){
                Cells c{cell(2,size),cell(1,size),cell(3,L)};
                check(size,c,{{t+d,1,1,reply},{t,1,1,P},{t,1,99,P},{t+1,1,1,P}});
                check(size,c,{{t,1,1,P},{t+1,1,1,P},{t+d,1,1,reply}});
            }
            check(M,mixed,{{t,1,1,R},{t+d,2,2,P},{t+d+70,2,2,reply},{t,1,1,P}});
            if(n>=5){
                check(M,mixed,{{t,1,1,J},{t+d,2,3,reply},{t+1,1,1,O}});
                check(M,mixed,{{t,1,1,P},{t+d,1,1,J},{t+d,2,3,P},{t+d+60,2,3,reply}});
                check(M,mixed,{{t,1,1,R},{t+d,2,2,J},{t+d,3,3,reply}});
                check(M,mixed,{{t,1,2,J},{t,1,1,P},{t+d,1,1,reply}});
                check(S,{cell(1,S),cell(2,S),cell(3,M)},{{t,1,1,J},{t+d,2,3,reply}});
                check(L,{cell(1,L),cell(2,L)},{{t,1,1,P},{t+d,1,1,J}});
            }
        }
    }
    std::cout<<"{\"stable\":"<<total[0]<<",\"changed\":"<<total[1]<<",\"wrongStable\":"<<bad[0]<<",\"wrongChanged\":"<<bad[1]<<",\"firstTrace\":"<<first<<"}\n";
}
