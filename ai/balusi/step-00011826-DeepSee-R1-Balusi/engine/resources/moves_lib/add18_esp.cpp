// effect_info 2406、2260、2407。逐项检查弱化是否真正落地。
#include "common.h"
namespace {
EffectResult silence18(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    bool success=false;
    for(int i=0;i<6;++i)success|=g_core->stat_drop(ctx,t,i,a.int_args[2],s)==StatDropResult::SUCCESS;
    if(!success)g_core->pp_reduce(ctx,t,a.int_args[3]);
    return EffectResult::kOk;
}
EffectResult protect18(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0],except=a.int_args[3];
    EFFECT_ARG_GUARD(except>=0&&except<64,2260,a,"异常码越界");
    ctx->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),~(1ULL<<except),a.int_args[2],2260,false,EffectScope::ON_STAGE,0,2260);
    return EffectResult::kOk;
}
EffectResult ppHit18(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0],diff=0;
    EFFECT_ARG_GUARD(a.int_args[2]>0,2407,a,"PP 步长必须为正");
    for(auto& sk:ctx->getPet(1-s).skills)diff+=std::max(0,sk.pp);
    for(auto& sk:ctx->getPet(s).skills)diff-=std::max(0,sk.pp);
    int amount=diff/a.int_args[2]*a.int_args[3];
    if(amount>0)g_core->deal_pink_damage(ctx,1-s,amount,DamageKind::FIXED,s);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2406,silence18)
SKILL_EFFECT(2260,protect18)
SKILL_EFFECT(2407,ppHit18)
