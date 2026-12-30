#include "locker.hpp"
#include <iostream>
using namespace locker;
int main(){
    const Cell m{1,Size::M,true,true,false}, l{2,Size::L,true,true,false};
    if(dispatch(Size::M,{l},{}).status!=Status::NoAvailable) return 1;
    if(dispatch(Size::M,{m},{}).end_ms!=200) return 2;
    if(dispatch(Size::M,{m},{{70,1,1,Ack::Rejected},{20,1,1,Ack::Opened}}).end_ms!=20) return 3;
    if(dispatch(Size::M,{m},{{100,1,1,Ack::Pending}}).end_ms!=170) return 4;
    std::cout<<"public OK\n";
}
