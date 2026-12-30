#pragma once
#include <array>
namespace viers09 {
struct History{
    int truth=-1,zero=-1,hit=-1,attack=0,immune=-1;
    bool pending=false;
    std::array<int,5> stock{};
    std::array<bool,6> gold{};
};
inline History& history(BattleContext* c,int s,int i){
    auto& v=c->seerRobot[s].elfPets[i].soulmark_storage[251309];
    if(!v.has_value())v=History{};
    return std::any_cast<History&>(v);
}
inline History& current(BattleContext* c,int s){return history(c,s,c->on_stage[s]);}
inline bool previous(BattleContext* c,int r){return r>=0 && r+1==c->roundCount;}
}
