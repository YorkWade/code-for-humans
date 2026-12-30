#include "locker.hpp"
using namespace locker;
constexpr auto M=Size::M, S=Size::S, L=Size::L;
constexpr auto O=Ack::Opened, R=Ack::Rejected, P=Ack::Pending, J=Ack::Jammed;
int main(){
    const Cell a{1,S,true,true,false}, b{2,M,true,true,false}, c{3,M,true,true,false};
    const Cell d{4,L,true,true,false}, e{5,L,true,true,false}, f{6,L,true,true,false};
    auto show=[](Result r){emit(int(r.status),r.end_ms,int(r.sends.size()));};
    show(dispatch(M,{d},{}));
    show(dispatch(M,{e,d},{{60,1,4,P},{130,1,4,R}}));
    show(dispatch(L,{f,d,e},{{121,1,4,O},{61,1,4,P},{120,1,4,R}}));
    show(dispatch(S,{b,a,d},{{155,2,2,O},{60,1,1,J},{59,1,2,O}}));
    show(dispatch(M,{b,c,d,e},{{210,2,4,O},{100,1,2,P},{150,1,2,J}}));
    show(dispatch(M,{b,c,d,e},{{241,2,3,O},{170,1,2,R},{100,1,2,P},{170,2,3,P}}));
    show(dispatch(M,{c,b,d,e},{{200,1,2,P},{250,1,2,J}}));
    show(dispatch(L,{d,e,f},{{60,1,4,P},{130,1,4,P},{131,1,4,O}}));
    show(dispatch(M,{f,e,d},{{120,1,4,R},{120,2,5,P},{120,2,5,J},{120,2,5,O}}));
    show(dispatch(S,{a,c,b,d},{{200,1,1,P},{250,1,1,R},{250,2,2,O}}));
}
