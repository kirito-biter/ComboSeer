#include "common.h"
#include "../add16_pp.h"
namespace {
constexpr int burn=2124001,bleed=2124002;
EffectResult start(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    auto& p=c->getPet(s);
    for(int t:{s,1-s})g_core->pp_reduce(c,t,1);
    int n=bell16::deficit(c)*5;
    for(auto* bank:{&p.shield_bank_,&p.hood_bank_}){
        int have=bank->quantity_of(2124);
        if(have)bank->refresh_source(2124,std::min(500,have+n));
        else if(n)bank->add(ShieldBank::kSoulShieldPriority,std::min(500,n),2124,0);
    }
    if(any_int_or(p.on_stage_storage[burn],-1)==c->roundCount)c->ws.damage_add_pct[s]+=100;
    return EffectResult::kOk;
}
EffectResult after(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(any_int_or(c->getPet(s).on_stage_storage[bleed],-1)==c->roundCount&&
       c->skill_use_seq[s]>c->ws.skill_use_seq_round_start[s]&&c->ws.skill_type_view[s]!=int(SkillType::Attribute))
        g_core->deal_pink_damage(c,1-s,300,DamageKind::FIXED,s);
    return EffectResult::kOk;
}
EffectResult finish_stage(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],o=1-s;
    auto& v=c->getPet(s).on_stage_storage;
    bool fire=g_core->has_active_anomaly(c,o,2),blood=g_core->has_active_anomaly(c,o,16);
    if(fire)v[burn]=c->roundCount+1;
    if(blood)v[bleed]=c->roundCount+1;
    if(!fire&&!blood){
        for(int i:{2,3,4})g_core->stat_change(c,o,i,1);
        c->grant_immunity(o,ImmunityType::SKILL_HEAL_BLOCK,coverage_all(),0,2,0,true,EffectScope::ON_STAGE,
            0,2124,ImmunityTier::Modern,[o](const BattleContext* b,int){
                auto st=b->currentState;
                return b->is_second_mover(o)?st>=State::BATTLE_SECOND_ACTION_START&&st<=State::BATTLE_SECOND_EXTRA_ACTION:
                   st>=State::BATTLE_FIRST_ACTION_START&&st<=State::BATTLE_FIRST_EXTRA_ACTION;
            },nullptr,true);
    }
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2124,{SoulMarkNodeRef(State::BATTLE_ROUND_START,start),
    SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION,after),
    SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION,after),
    SoulMarkNodeRef(State::BATTLE_ROUND_END,finish_stage)})
