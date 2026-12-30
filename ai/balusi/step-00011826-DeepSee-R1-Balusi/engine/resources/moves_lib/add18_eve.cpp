// effect_info 2339、2341、2052。先制在选择期处理，回血与伤害下限只在命中时提供。
#include "common.h"
namespace {
EffectResult tide(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    bool other=c->roundChoice[t][0]==1&&c->roundChoice[t][1]!=4;
    if(other)c->ws.preemptive_level[s]-=3;
    c->event_center_.register_watcher(EventType::EVENT_HIT,s,c->roundCount,1,false,
        [s,other](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s||b->ws.hit_invalid_detected[s])return;
            if(!other){heal_max_hp_fraction(b,s,3);return;}
            int r=b->roundCount;
            b->register_damage_effect(DamagePhase::FLOOR,s,DamageEffectCategory::MITIGATE,
                [r](BattleContext* x,int u){
                    auto& d=x->resolvedDamage;
                    if(x->roundCount==r&&d.attackerId==u&&d.isRed)d.final=std::max(d.final,3*x->ws.round_taken_attack_damage[u]);
                });
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2339);
    return EffectResult::kOk;
}
// 2341 问的是是否击败。护盾完全吸收时没有落血事件，须在本人行动后看原目标。
EffectResult finishReopen(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],target=a.int_args[1];
    if(c->seerRobot[1-s].elfPets[target].hp>0)c->plugin_storage[4816180+s]=1;
    return EffectResult::kOk;
}
EffectResult reopen(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    for(auto when:{State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION}){
        Effect e(2341,0,s,0,EffectArgs(std::vector<int>{s,c->on_stage[1-s]}),&finishReopen);
        auto ce=std::make_unique<ContinuousEffect>(e,when,s,1,c->roundCount);
        ce->source_id_=2341;
        ce->once_=true;
        c->skills_effects.register_effect(when,s,std::move(ce),c->round_effect_valid_id[s]);
    }
    return EffectResult::kOk;
}
EffectResult critTick(BattleContext* c,const EffectArgs& a){
    c->ws.must_crit[1-a.int_args[0]]=true;
    return EffectResult::kOk;
}
EffectResult enemyCrit(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],n=a.int_args[2];
    int start=register_round_effect(c,State::BATTLE_ROUND_START,s,2052,n,{s,1-s},&critTick);
    if(start==c->roundCount)critTick(c,a);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2339,tide)
SKILL_EFFECT(2341,reopen)
SKILL_EFFECT(2052,enemyCrit)
