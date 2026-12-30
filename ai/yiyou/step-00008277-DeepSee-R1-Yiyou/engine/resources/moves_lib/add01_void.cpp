// effect_info 2253,2254. 见 test/scenario/scenario_10101_add01_void.cpp
#include "limited_skill.h"
namespace {
EffectResult difference(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(ctx && a.int_args && a.int_count>=4,2253,a,"missing difference parameters");
    const int s=a.int_args[0],t=1-s, type[2]={a.int_args[3],0};
    const int amount=int(std::abs(ctx->getPet(s).hp-ctx->getPet(t).hp)*1LL*a.int_args[2]/100);
    if(amount>0) g_core->deal_attribute_damage(ctx,t,amount,type,s);
    return EffectResult::kOk;
}
EffectResult expand(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(ctx && a.int_args && a.int_count>=5 && a.int_args[3]>0,2254,a,"missing cost parameters");
    const int s=a.int_args[0],slot=ctx->on_stage[s],before=max_hp_of(ctx,s);
    const int after=g_core->reduce_max_hp_pct(ctx,s,slot,a.int_args[2],1);
    if(after<1 || after>=before) return EffectResult::kOk;
    auto& spent=ctx->getPet(s).soulmark_storage[22540001];
    spent=any_int_or(spent)+before-after;
    const int pct=any_int_or(spent)/a.int_args[3]*a.int_args[4];
    limited_skill::watch(ctx,s,2254,EventType::EVENT_SKILL_USED,WatcherScope::TEAM,0,
        [s,slot,pct](BattleContext* b,const BattleEvent& e){
            if(e.actor==s && b->on_stage[s]==slot && !e.used_attribute)
                b->ws.damage_add_pct[s]+=pct;
            return false;
        });
    return EffectResult::kOk;
}
STATE_DISPLAY(22540001,"宇宙胎动消耗上限","int")
}
SKILL_EFFECT(2253,difference)
SKILL_EFFECT(2254,expand)
