#include "locker.hpp"
#include <iostream>
using namespace locker;
int main(){
    const Cell m{1,Size::M,true,true,false}, l{2,Size::L,true,true,false};
    if(dispatch(Size::M,{l},{}).status!=Status::NoAvailable) return 1;
    if(dispatch(Size::M,{m},{}).end_ms!=200) return 2;
    std::cout<<"public OK\n";
}
