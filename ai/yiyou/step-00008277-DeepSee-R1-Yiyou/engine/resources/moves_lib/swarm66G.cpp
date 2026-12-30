// effect_info 2072 / 1861 / 841. 选择期、无效趟和命中趟分别处理。
// 证据与载体见 docs/swarm/66G.md，复现见 15600、15601。
#include "common.h"
namespace {
EffectResult abnormal_priority(BattleContext* ctx,const EffectArgs& a) {
    int s=a.int_args[0];
    if(ctx->has_any_active_abnormal_status(s)){
        ++ctx->ws.preemptive_level[s];
        ctx->ws.must_hit_grant[s]=true;
    }
    return EffectResult::kOk;
}
EffectResult invalid_silence(BattleContext* ctx,const EffectArgs& a) {
    const int s=a.int_args[0],t=1-s;
    g_core->break_round_effects(ctx,t);
    g_core->apply_anomaly_checked(ctx,t,int(AbnormalStatusId::Silence),3,s,100,ChanceSource::Skill);
    return EffectResult::kOk;
}
EffectResult mutual_loss(BattleContext* ctx,const EffectArgs& a) {
    EFFECT_ARG_GUARD(a.int_count>=3 && a.int_args[2]>0,841,a,"需要正分母");
    const int s=a.int_args[0],t=1-s,n=a.int_args[2];
    const int own=max_hp_of(ctx,s)/n,other=max_hp_of(ctx,t)/n;
    g_core->deal_pink_damage(ctx,t,other,DamageKind::PERCENT_VALUE,s);
    g_core->deal_pink_damage(ctx,s,own,DamageKind::PERCENT_VALUE,s);
    return EffectResult::kOk;
}
SKILL_EFFECT(2072,abnormal_priority)
SKILL_EFFECT(1861,invalid_silence)
SKILL_EFFECT(841,mutual_loss)
}
