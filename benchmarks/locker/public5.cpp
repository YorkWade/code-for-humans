#include "locker.hpp"
#include <iostream>
using namespace locker;
int main(){
    const Cell m{1,Size::M,true,true,false}, l{2,Size::L,true,true,false};
    if(dispatch(Size::M,{l},{}).status!=Status::NoAvailable) return 1;
    if(dispatch(Size::M,{m},{}).end_ms!=200) return 2;
    if(dispatch(Size::M,{m},{{70,1,1,Ack::Rejected},{20,1,1,Ack::Opened}}).end_ms!=20) return 3;
    if(dispatch(Size::M,{m},{{100,1,1,Ack::Pending}}).end_ms!=170) return 4;
    if(dispatch(Size::L,{l},{}).end_ms!=120) return 5;
    const Cell b{3,Size::M,true,true,false};
    if(dispatch(Size::M,{m,b},{{5,1,1,Ack::Jammed}}).status!=Status::AllRejected) return 6;
    std::cout<<"public OK\n";
}
