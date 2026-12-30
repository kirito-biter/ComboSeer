// effect_info 1640/1665/2222/2358/2359/2365；见 scenario_10900_add09_dragon。
#include "common.h"
namespace {
constexpr auto ok=EffectResult::kOk;
EffectResult crit(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(c->getPet(s).hp==max_hp_of(c,s)) c->ws.must_crit[s]=true;
    return ok;
}
EffectResult prepare(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    for(auto state:{State::BATTLE_FIRST_ACTION_START,State::BATTLE_SECOND_ACTION_START})
        register_round_effect(c,state,s,1640,1,{s},crit);
    return ok;
}
EffectResult full(BattleContext* c,const EffectArgs& a){
    int t=a.int_args[1];
    if(c->getPet(t).hp==max_hp_of(c,t)) c->ws.damage_add_pct[1-t]+=a.int_args[2];
    return ok;
}
EffectResult grow(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],dead=0;
    for(auto& p:c->seerRobot[s].elfPets) if(p.id>0 && p.hp<=0) ++dead;
    bool twice=roll_skill_percent(*c,1665,0,s,1-s,std::min(100,dead*a.int_args[3]));
    all_stats_up(c,s,a.int_args[2]*(twice?2:1));
    return ok;
}
template<int N> EffectResult pierce(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],i=0;
    for(auto& d:c->extra_spirits[s]){
        if(d.source_effect_id!=2447 || i++!=N || d.state!=ExtraSpiritState::DEAD) continue;
        if constexpr(N==0) c->grant_penetration(s,1,true,false,0,1,RuleCategory::PENETRATE_ATTACK,EffectScope::ON_STAGE,2359);
        else c->ws.boost_pierced[1-s]=true;
    }
    return ok;
}
EffectResult transform(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    c->event_center_.register_watcher(EventType::EVENT_SKILL_INVALID,s,c->roundCount,1,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s) return;
            if(b->getPet(s).on_stage_storage.count(2365)){ b->getPet(s).on_stage_storage[2365]=2; return; }
            b->getPet(s).on_stage_storage[2365]=2;
            b->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,b->roundCount,0,false,
                [s](BattleContext* w,const BattleEvent& use) mutable {
                    auto& left=std::any_cast<int&>(w->getPet(s).on_stage_storage.at(2365)); if(use.actor!=s || use.used_attribute || !left) return;
                    --left;
                    w->ws.view_elementalAttributes[1-s][0]=15;
                    w->ws.view_elementalAttributes[1-s][1]=0;
                },WatcherScope::ON_STAGE,b->watcher_valid_id[s],2365);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2365);
    return ok;
}
}
SKILL_EFFECT(1640,prepare)
SKILL_EFFECT(1665,grow)
SKILL_EFFECT(2222,full)
static constexpr auto& darkPierce=pierce<1>;
SKILL_EFFECT(2358,darkPierce)
static constexpr auto& goldPierce=pierce<0>;
SKILL_EFFECT(2359,goldPierce)
SKILL_EFFECT(2365,transform)
