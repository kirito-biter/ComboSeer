// effect_info 1693. 免疫与护罩吸收按 PinkDamageResolved 区分，见 scenario_10102_add01_gaia.cpp
#include "use_window.h"
namespace {
EffectResult strike1693(BattleContext* ctx,const EffectArgs& a){
    const int s=a.int_args[0],t=1-s;
    if(!executed_skill_this_round(ctx,s) || ctx->getPet(t).hp<=0) return EffectResult::kOk;
    const int amount=max_hp_of(ctx,t)/a.int_args[2];
    if(amount<=0) return EffectResult::kOk;
    g_core->deal_pink_damage(ctx,t,amount,DamageKind::PERCENT_VALUE,s);
    const auto& p=ctx->resolvedPink;
    if(p.target==t && p.actor==s && p.final<=0 && p.absorbed<=0 && p.true_damage<=0 && ctx->getPet(t).hp>0)
        g_core->deal_true_damage(ctx,t,a.int_args[3],s);
    return EffectResult::kOk;
}
EffectResult window1693(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(ctx && a.int_args && a.int_count>=5 && a.int_args[3]>0,1693,a,"expected rounds, divisor, true damage");
    const int s=a.int_args[0];
    for(auto st:{State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION})
        register_cast_window<strike1693>(ctx,st,s,1693,a.int_args[2],{s,1-s,a.int_args[3],a.int_args[4]});
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1693,window1693)
