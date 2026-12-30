// effect_info 2587。实际清除种数整除分组，先手含当轮，后手从下一轮开始。
#include "common.h"
namespace {
EffectResult lock(BattleContext* ctx,const EffectArgs& a){
    const int t=a.int_args[1];
    if(ctx->watcher_valid_id[t]==a.int_args[2])ctx->suppress_extra_action(t);
    return EffectResult::kOk;
}
EffectResult dispel_lock(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=4&&a.int_args[2]>0,2587,a,"种数、回合");
    const auto v=a.int_args;
    int s=v[0],t=v[1];
    int n=g_core->dispel_active_anomalies(ctx,t)/v[2]*v[3];
    if(n<=0)return EffectResult::kOk;
    if(!ctx->is_second_mover(s)){
        ctx->suppress_extra_action(t);
        --n;
    }
    if(n>0)register_next_rounds_effect(ctx,State::BATTLE_ROUND_START,s,2587,n,{s,t,ctx->watcher_valid_id[t]},lock);
    return EffectResult::kOk;
}
SKILL_EFFECT(2587,dispel_lock)
}
