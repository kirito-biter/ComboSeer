// effect_info 1792, skill_types 69 光暗影。见 scenario_11500。
#include "common.h"
namespace {
EffectResult pilgrimage(BattleContext* c,const EffectArgs& a){
    auto* ctx=c;
    EFFECT_ARG_GUARD(c && a.int_count>=3,1792,a,"owner target 点数");
    int s=a.int_args[0];
    auto& bank=c->getPet(s).shield_bank_;
    int points=a.int_args[2]*(bank.total()?1:2);
    const int lightShadow[2]={69,0};
    g_core->deal_attribute_damage(c,1-s,points,lightShadow,s);
    if(bank.quantity_of(1792)>0)bank.refresh_source(1792,points);
    else bank.add(0,points,1792,0);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1792,pilgrimage)
