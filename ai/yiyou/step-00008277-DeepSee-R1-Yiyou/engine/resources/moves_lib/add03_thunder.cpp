// effect_info 1607。参考 2351，先看这次攻击结果再附加百分比伤害。
#include "common.h"
namespace {
EffectResult follow(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    if(ctx->getPet(1-s).hp>0)
        g_core->deal_pink_damage(ctx,1-s,max_hp_of(ctx,s)/a.int_args[2],DamageKind::PERCENT_VALUE,s);
    return EffectResult::kOk;
}
EffectResult arm(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=3&&a.int_args[2]>0,1607,a,"缺伤害分母");
    int s=a.int_args[0];
    State st=acting_side_is_first(ctx)?State::BATTLE_FIRST_AFTER_ACTION:State::BATTLE_SECOND_AFTER_ACTION;
    Effect e(1607,0,s,0,EffectArgs(std::vector<int>{s,1-s,a.int_args[2]}),&follow);
    ctx->register_skill_effect(st,s,std::make_unique<ContinuousEffect>(e,st,s,1,ctx->roundCount));
    return EffectResult::kOk;
}
SKILL_EFFECT(1607,arm)
}
