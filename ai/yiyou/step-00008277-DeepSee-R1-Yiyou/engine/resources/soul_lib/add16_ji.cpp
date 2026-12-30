// effect_icon 2177。满血、满PP均按回合开始快照，避免被先手打掉后改变结论。
#include "common.h"
#include "../absorb.h"
namespace {
constexpr int full=2177001,drain=2177002;
bool beats(BattleContext* c,int s){
    return g_core->restraint_multiplier(c->getPet(s).elementalAttributes.data(),
                                        c->getPet(1-s).elementalAttributes.data())>1.;
}
bool healthy(ElfPet& p){return p.hp==p.numericalBase[NumericalPropertyIndex::HP];}
EffectResult start(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],i=c->roundChoice[s][1];
    auto& p=c->getPet(s);
    p.on_stage_storage[drain]=healthy(p)?(beats(c,1-s)?2:1):0;
    if(healthy(c->getPet(1-s)))c->ws.damage_add_pct[s]+=beats(c,s)?100:50;
    if(c->roundChoice[s][0]==1&&i>=0&&i<5){
        auto& sk=p.skills[i];
        p.on_stage_storage[full]=int(sk.pp==sk.maxPP);
        if(sk.pp!=sk.maxPP)c->ws.skill_pp_cost_multiplier[s]=0;
    }
    return EffectResult::kOk;
}
EffectResult priority(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(c->roundChoice[s][0]==1)c->ws.preemptive_level[s]+=any_int_or(c->getPet(s).on_stage_storage[full]);
    return EffectResult::kOk;
}
EffectResult after(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],n=any_int_or(c->getPet(s).on_stage_storage[drain]);
    if(n&&c->skill_use_seq[s]>c->ws.skill_use_seq_round_start[s]&&c->ws.skill_type_view[s]!=int(SkillType::Attribute)){
        const int cap=c->getPet(1-s).numericalBase[NumericalPropertyIndex::HP];
        absorb_hp::take(c,s,1-s,cap*(n==1?1:2)/5,DamageKind::PERCENT_VALUE);
    }
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2177,{SoulMarkNodeRef(State::BATTLE_ROUND_START,start),
    SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT,priority),
    SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION,after),
    SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION,after)})
