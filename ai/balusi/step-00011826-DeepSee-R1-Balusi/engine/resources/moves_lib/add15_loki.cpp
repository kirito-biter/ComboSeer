// effect_info 1795-1798，DES 459，见 11501、11503。
#include "limited_skill.h"
#include "add09_carrier.h"
namespace {
int stacks(const ElfPet& p){
    for(auto& m:p.marks)if(m.name=="堕恶神祇")return m.count;
    return 0;
}
EffectResult hits(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(ctx&&a.int_count>=4,1795,a,"owner target base step");
    int s=a.int_args[0],n=a.int_args[2]+stacks(ctx->getPet(s))*a.int_args[3];
    ctx->ws.combo_count_resolver[s]=[n](BattleContext*){return n;};
    return EffectResult::kOk;
}
EffectResult extra(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(ctx&&a.int_count>=4,1796,a,"owner target pct layers");
    int s=a.int_args[0],f=1-s;
    int amount=ctx->getPet(f).numericalBase[NumericalPropertyIndex::HP]*a.int_args[2]/100;
    if(stacks(ctx->getPet(s))>=a.int_args[3])g_core->deal_true_damage(ctx,f,amount,s);
    else g_core->deal_pink_damage(ctx,f,amount,DamageKind::PERCENT_VALUE,s);
    return EffectResult::kOk;
}
EffectResult resetBonus(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(ctx&&a.int_count>=3,1797,a,"owner target bonus");
    int s=a.int_args[0],n=a.int_args[2];
    limited_skill::watch(ctx,s,1797,EventType::EVENT_OPPONENT_DEFEATED,WatcherScope::ON_STAGE,1,
        [s,n](BattleContext* c,const BattleEvent& e){
            if(e.actor!=s)return false;
            auto& v=c->getPet(s).soulmark_storage[1797];
            v=std::min(3,any_int_or(v)+n);
            return true;
        });
    return EffectResult::kOk;
}
EffectResult punish(BattleContext* ctx,const EffectArgs& a){
    auto x=a.int_args;
    int s=x[0],f=1-s;
    if(ctx->roundCount<x[4])return EffectResult::kOk;
    bool landed=false;
    if(!executed_skill_this_round(ctx,f)||!executed_skill_is_attack(ctx,f)){
        auto r=g_core->apply_anomaly_checked(ctx,f,x[2],random_anomaly_duration(),s,x[1],ChanceSource::Skill);
        landed=anomaly_triggered(r);
    }
    if(!landed)g_core->seal_skill(ctx,s,f,1798,true,false,x[3],0,false,-1,EffectScope::ON_STAGE,false,100,false);
    return EffectResult::kOk;
}
EffectResult delay(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(ctx&&a.int_count>=5,1798,a,"owner target chance status count");
    auto x=a.int_args;
    register_next_rounds_effect(ctx,State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END,x[0],1798,1,
                                {x[0],x[2],x[3],x[4],ctx->roundCount+1},punish);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1795,hits)
SKILL_EFFECT(1796,extra)
SKILL_EFFECT(1797,resetBonus)
SKILL_EFFECT(1798,delay)
