#pragma once
#include "order.hpp"
using namespace shop;
struct Query { Cart cart; std::vector<Event> events; };
inline std::vector<Query> queries() {
    using K=Kind;
    Cart a{{3,1},{2601,3000},{{{2,1},{2,1}}},true,1555,7};
    Cart b{{2,1},{2100,800},{{{1,1},{2,0}}},true,1001,6};
    Cart c{{1,0},{700,100},{{{1,0},{0,0}}},false,0,5};
    Cart d{{2,2},{6000,7500},{{{2,0},{0,1}}},true,1000,10};
    return {
        {a,{}},
        {d,{{1,1,K::Cancel}}},
        {c,{{1,1,K::Pay,0,0,700},{1,2,K::Pay,0,0,1200}}},
        {c,{{1,6,K::Pay,0,0,1200},{2,7,K::Tick}}},
        {a,{{1,1,K::Pay,0,0,9248},{2,2,K::Ship,0,2},{3,3,K::Cancel},{4,4,K::Return,0,1}}},
        {b,{{1,1,K::Pay,0,0,4499},{2,2,K::Ship,0,2},{3,3,K::Return,0,1},{4,4,K::Success},{5,5,K::Cancel}}},
        {c,{{1,5,K::Tick},{2,6,K::Pay,0,0,1200},{3,7,K::Fail},{4,11,K::Tick},{5,12,K::Tick},{6,13,K::Fail},{7,14,K::Success}}},
        {b,{{1,1,K::Pay,0,0,4499},{2,2,K::Ship,1,1},{3,3,K::Cancel},{4,4,K::Fail},{5,5,K::Return,1,1},{6,9,K::Tick},{7,9,K::Fail},{8,19,K::Tick},{9,20,K::Fail}}},
        {c,{{1,1,K::Pay,0,0,1200},{2,2,K::Ship,0,1},{3,3,K::Cancel},{4,4,K::Return,0,1},{5,5,K::Success}}},
        {c,{{1,4,K::Tick},{1,5,K::Tick},{2,6,K::Cancel},{3,7,K::Pay,0,0,1200}}}
    };
}
