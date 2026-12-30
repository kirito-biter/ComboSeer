#include "limited_skill.h"
#include "../add16_pp.h"
namespace {
EffectResult slash(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(g_core->has_active_anomaly(c,1-s,a.int_args[2]))
        limited_skill::nullify_attack(c,s,1981,a.int_args[3]);
    return EffectResult::kOk;
}
EffectResult drain(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],empty=0;
    for(auto& sk:c->getPet(1-s).skills) if(sk.id>0&&sk.pp==0)++empty;
    const int n = a.int_args[2] + (empty >= a.int_args[3] ? a.int_args[4] : 0);
    (void)g_core->drain_hp_amount(c, s, 1-s, n);
    return EffectResult::kOk;
}
EffectResult blade(BattleContext* c,const EffectArgs& a){
    c->ws.damage_add_pct[a.int_args[0]]+=bell16::deficit(c)/a.int_args[2]*a.int_args[3];
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1981,slash)
SKILL_EFFECT(1723,drain)
SKILL_EFFECT(2023,blade)
