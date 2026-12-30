#pragma once
#include "common.h"
namespace add12 {
inline const auto& row(BattleContext* c,int s){
    return c->getPet(s).soulMark.args.owned_int_args;
}
inline int read(BattleContext* c,int key){
    auto it=c->plugin_storage.find(key);
    if(it!=c->plugin_storage.end())if(auto p=std::any_cast<int>(&it->second))return *p;
    return -1;
}
inline bool acting(BattleContext* c,int s){
    return c->is_second_mover(s)==(c->currentState==State::BATTLE_SECOND_BEFORE_SKILL_HIT
        || c->currentState==State::BATTLE_SECOND_AFTER_ACTION);
}
inline bool attack(BattleContext* c,int s){
    return c->roundChoice[s][0]==1 && c->getPet(s).skills[c->roundChoice[s][1]].type!=SkillType::Attribute;
}
}
#define ADD12_NODE(st,fn) SOUL_NODE(State::st,&fn,false,false,SoulScope::STAGE,true)
#define ADD12_USE(fn) ADD12_NODE(BATTLE_FIRST_BEFORE_SKILL_HIT,fn), ADD12_NODE(BATTLE_SECOND_BEFORE_SKILL_HIT,fn)
#define ADD12_AFTER(fn) ADD12_NODE(BATTLE_FIRST_AFTER_ACTION,fn), ADD12_NODE(BATTLE_SECOND_AFTER_ACTION,fn)
