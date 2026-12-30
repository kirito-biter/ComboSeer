// effect_info 1336/1337/2350/2353, see scenario 10701.
#include "use_window.h"
#include "add09_carrier.h"
namespace {
EffectResult extra(BattleContext* ctx,const EffectArgs& a) {
    int s=a.int_args[0];
    // BEFORE_SKILL_HIT is after the control gate. Read attack before this
    // move can raise it. Recasting refreshes the window without a second hit.
    auto& store=ctx->getPet(s).on_stage_storage;
    if(!store.count(133600) || any_int_or(store.at(133600))!=ctx->roundCount){
        store[133600]=ctx->roundCount;
        int n=max_hp_of(ctx,s)+ctx->ws.getTempAbilityValue(s,NumericalPropertyIndex::PHYSICAL_ATTACK);
        g_core->deal_pink_damage(ctx,1-s,n*a.int_args[3]/100,DamageKind::PERCENT_VALUE,s);
    }
    return EffectResult::kOk;
}
EffectResult frenzy(BattleContext* ctx,const EffectArgs& a) {
    EFFECT_ARG_GUARD(a.int_count>=4,1336,a,"turns, percent");
    int s=a.int_args[0], turns=a.int_args[2];
    extra(ctx,a);
    for(auto st:{State::BATTLE_FIRST_BEFORE_SKILL_HIT,State::BATTLE_SECOND_BEFORE_SKILL_HIT})
        register_cast_window<extra>(ctx,st,s,1336,turns,{s,1-s,turns,a.int_args[3]});
    return EffectResult::kOk;
}
EffectResult fear(BattleContext* ctx,const EffectArgs& a) {
    EFFECT_ARG_GUARD(a.int_count>=5,1337,a,"chance,status,fallback");
    int s=a.int_args[0],t=1-s;
    if(ctx->getPet(s).hp>ctx->getPet(t).hp){
        auto r=g_core->apply_anomaly_checked(ctx,t,a.int_args[3],random_anomaly_duration(),s,a.int_args[2],ChanceSource::Skill);
        if(anomaly_triggered(r)) return EffectResult::kOk;
    }
    g_core->break_round_effects(ctx,t);
    return EffectResult::kOk;
}
EffectResult consume(BattleContext* ctx,const EffectArgs& a) {
    EFFECT_ARG_GUARD(a.int_count>=3,2353,a,"HP percent");
    int s=a.int_args[0], broken=0;
    auto& p=ctx->getPet(s);
    int amount=p.shield_bank_.consume(p.shield_bank_.total(),&broken);
    if(!amount) {
        amount=std::clamp(max_hp_of(ctx,s)*a.int_args[2]/100,0,std::max(0,p.hp-1));
        p.hp-=amount;
    }
    while(broken-->0)ctx->event_center_.emit(BattleEvent{EventType::EVENT_SHIELD_BROKEN,-1,s});
    if(amount)g_core->deal_pink_damage(ctx,1-s,amount,DamageKind::FIXED,s);
    return EffectResult::kOk;
}
EffectResult recover(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    if(ctx->roundCount==a.int_args[2] && ctx->resolvedDamage.attackerId==s && ctx->resolvedDamage.final>0)
        g_core->heal_amount(ctx,s,ctx->resolvedDamage.final);
    return EffectResult::kOk;
}
EffectResult minimum(BattleContext* ctx,const EffectArgs& a) {
    EFFECT_ARG_GUARD(a.int_count>=3,2350,a,"HP lost percent");
    int s=a.int_args[0];
    bool down=false;
    for(int i=0;i<6;++i)down|=ctx->ability_levels[1-s][i]<0;
    int floor=(max_hp_of(ctx,s)-ctx->getPet(s).hp)*a.int_args[2]*(down?1:2)/100;
    ctx->ws.damage_floor[s]=std::max(ctx->ws.damage_floor[s],floor);
    if(!down)register_round_effect(ctx,ctx->is_second_mover(s)?State::BATTLE_SECOND_AFTER_ACTION:
        State::BATTLE_FIRST_AFTER_ACTION,s,2350,1,{s,1-s,ctx->roundCount},recover);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1336,frenzy)
SKILL_EFFECT(1337,fear)
SKILL_EFFECT(2353,consume)
SKILL_EFFECT(2350,minimum)
