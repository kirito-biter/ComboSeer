// effect_info 1431/1432/1434/1435/1437. Runtime mark from effect_des 403.
#include "common.h"
namespace {
int life(BattleContext* ctx,int s){
    for(auto& m:ctx->getPet(s).marks)if(m.id==403 && m.name=="辛")return m.count;
    return -1;
}
EffectResult sorrow(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    if(life(ctx,s)==0){
        ++ctx->ws.preemptive_level[s];
        ctx->ws.crit_rate_add[s]+=25;
    }
    return EffectResult::kOk;
}
EffectResult protect(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0],hp=life(ctx,s);
    if(hp==0 || (hp>0 && roll_skill_percent(*ctx,1432,0,s,1-s,50)))
        ctx->grant_immunity(s,ImmunityType::BREAK,coverage_all(),0,2,0,false,EffectScope::ON_STAGE,0,1432);
    return EffectResult::kOk;
}
EffectResult half(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    if(life(ctx,s)==0)ctx->register_damage_effect(DamagePhase::REDUCE_PCT,s,DamageEffectCategory::MITIGATE,
        [s,ready=true](BattleContext* b,int)mutable{
            auto& d=b->resolvedDamage;
            if(ready && d.defenderId==s && d.isRed && d.final>0){d.reduce_general(50);ready=false;}
        });
    return EffectResult::kOk;
}
EffectResult reverseXin(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    if(life(ctx,s)>0 && g_core->stat_reversal(ctx,s)==StatReversalResult::REVERSED)
        ctx->grant_skill_invalid(s,1-s,-1,1435,SealKind::SEAL_ATTRIBUTE,0,2,true);
    return EffectResult::kOk;
}
EffectResult siphon(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    if(a.int_args[2]==ctx->roundCount && ctx->resolvedDamage.attackerId==s && ctx->resolvedDamage.final>0)
        g_core->heal_amount(ctx,s,ctx->resolvedDamage.final/2);
    return EffectResult::kOk;
}
EffectResult judge(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    if(life(ctx,s)==0)return effect_set_damage_amp_extra(ctx,EffectArgs(std::vector<int>{s,1-s,50}));
    if(life(ctx,s)>0)register_round_effect(ctx,ctx->is_second_mover(s)?State::BATTLE_SECOND_AFTER_ACTION:
        State::BATTLE_FIRST_AFTER_ACTION,s,1437,1,{s,1-s,ctx->roundCount},siphon);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1431,sorrow)
SKILL_EFFECT(1432,protect)
SKILL_EFFECT(1434,half)
SKILL_EFFECT(1435,reverseXin)
SKILL_EFFECT(1437,judge)
