// 38418/38419，先制与命中时效果分开。effect_info 2142、2503、2505。
#include "common.h"
#include "../add19_state.h"
namespace {
EffectResult priority_gate(BattleContext* ctx,const EffectArgs& a){
    // 星光 M4-2：只忽略正先制。等两边的选招先制都结算，再看最终正负。
    const int foe=a.int_args[1];
    if(foe==0){
        if(ctx->ws.preemptive_level[foe]>0)ctx->ws.priority_nullified[foe]=true;
    }else{
        constexpr auto when=State::BATTLE_FIRST_MOVE_RIGHT;
        Effect check(2142,0,foe,-1,EffectArgs(std::vector<int>{foe}),
            [](BattleContext* c,const EffectArgs& args){
                int side=args.int_args[0];
                if(c->ws.preemptive_level[side]>0)c->ws.priority_nullified[side]=true;
                return EffectResult::kOk;
            });
        auto once=std::make_unique<ContinuousEffect>(check,when,foe,-1,ctx->roundCount);
        once->once_=true;
        ctx->passive_effects.register_effect(when,foe,std::move(once),ctx->round_effect_valid_id[foe]);
    }
    return EffectResult::kOk;
}
EffectResult pierce_duel(BattleContext* ctx,const EffectArgs& a){
    int t=a.int_args[1];
    auto& p=ctx->getPet(t);
    constexpr int bit=1<<static_cast<int>(DamageEffectCategory::MITIGATE);
    if(add19::duel(p)&&!(p.damage_suppress_mask&bit)){
        p.damage_suppress_mask|=bit;
        ctx->register_damage_effect(DamagePhase::FINAL_CORRECT,t,DamageEffectCategory::AMP,
            [round=ctx->roundCount](BattleContext* b,int side){
                if(b->roundCount==round)b->getPet(side).damage_suppress_mask&=~bit;
            });
    }
    return EffectResult::kOk;
}
EffectResult freeze(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=6&&a.int_args[3]>0,2505,a,"状态、步长、能力、次数");
    auto v=a.int_args;
    int s=v[0],key=992505000+s;
    auto& entry=ctx->plugin_storage[key];
    auto* used=std::any_cast<std::pair<int,int>>(&entry);
    if(!used||used->first!=ctx->watcher_valid_id[s]){
        entry=std::pair{ctx->watcher_valid_id[s],0};
        used=std::any_cast<std::pair<int,int>>(&entry);
    }
    if(used->second<add19::stat(ctx,s,v[4])/v[3]*v[5]){
        ++used->second;
        g_core->apply_anomaly_checked(ctx,v[1],v[2],random_anomaly_duration(),s,100,ChanceSource::Skill);
    }
    return EffectResult::kOk;
}
SKILL_EFFECT(2142,priority_gate)
SKILL_EFFECT(2503,pierce_duel)
SKILL_EFFECT(2505,freeze)
}
