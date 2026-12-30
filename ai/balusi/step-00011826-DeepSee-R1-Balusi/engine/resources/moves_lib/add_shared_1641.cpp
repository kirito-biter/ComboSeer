// 1641 逆魂之握等。红伤结算后按出手方的能力提升和治疗前血线判两段。
// 依据 effect_info 1641、场景 10303。复用 1249 的裸伤口径。
#include "common.h"
namespace {
EffectResult settle1641(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0],amount=ctx->ws.raw_attack_damage[s]*a.int_args[2]/100;
    bool boosted=false;
    for(int i=0;i<6;++i)boosted|=ctx->ability_levels[s][i]>0;
    if(!boosted||amount<=0)return EffectResult::kOk;
    bool low=ctx->getPet(s).hp*a.int_args[3]<max_hp_of(ctx,s);
    g_core->heal_amount(ctx,s,amount);
    if(low)g_core->deal_pink_damage(ctx,1-s,amount,DamageKind::PERCENT_VALUE,s);
    return EffectResult::kOk;
}
EffectResult prepare1641(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=4&&a.int_args[3]>0,1641,a,"缺百分比或分母");
    int s=a.int_args[0];
    auto st=acting_side_is_first(ctx)?State::BATTLE_FIRST_AFTER_ACTION:State::BATTLE_SECOND_AFTER_ACTION;
    Effect e(1641,0,s,0,EffectArgs(std::vector<int>(a.int_args,a.int_args+4)),&settle1641);
    ctx->register_skill_effect(st,s,std::make_unique<ContinuousEffect>(e,st,s,1,ctx->roundCount));
    return EffectResult::kOk;
}
SKILL_EFFECT(1641,prepare1641)
}
