#include "use_window.h"
// effect_info 2287：只将超出体力上限部分转盾。场景11204。
#include "common.h"
namespace {
EffectResult mountain_tick(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    int s=v[0];
    if(c->roundCount<v[2]||!executed_skill_this_round(c,s))return EffectResult::kOk;
    int cap=max_hp_of(c,s),overflow=cap/v[1]-(cap-c->getPet(s).hp);
    int gain=heal_max_hp_fraction(c,s,v[1]);
    if(gain>0)g_core->deal_pink_damage(c,1-s,gain,DamageKind::PERCENT_VALUE,s);
    if(overflow>0)c->getPet(s).shield_bank_.add(ShieldBank::kSoulShieldPriority,overflow,2287,0);
    return EffectResult::kOk;
}
EffectResult mountain(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    for(auto st:{State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION})
        register_window_from_now(c,st,v[0],2287,v[2],{v[0],v[3],c->roundCount},mountain_tick);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2287,mountain)
