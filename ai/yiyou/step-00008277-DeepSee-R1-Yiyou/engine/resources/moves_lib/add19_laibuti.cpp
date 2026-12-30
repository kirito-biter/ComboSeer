// effect_info 1822，用实际耗量判断是否翻倍。场景 11900。
#include "common.h"
namespace {
EffectResult spend(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=5,1822,a,"比例、阈值、次数");
    const auto* v=a.int_args;
    const int s=v[0], t=v[1];
    int total=0;
    for(int i=0;i<5;++i){
        const auto& sk=ctx->getPet(s).skills[i];
        int before=sk.pp;
        if(before<=0)continue;
        g_core->pp_zero_slot(ctx,s,i,-1);
        total+=before-sk.pp;
    }
    bool boosted=total>=v[3];
    g_core->deal_pink_damage(ctx,t,max_hp_of(ctx,s)*v[2]*(boosted?2:1)/100,DamageKind::PERCENT_VALUE,s);
    if(boosted)g_core->seal_skill(ctx,s,t,1822,false,true,v[4],0,false,-1,EffectScope::ON_STAGE,false,100,false);
    return EffectResult::kOk;
}
SKILL_EFFECT(1822,spend)
}
