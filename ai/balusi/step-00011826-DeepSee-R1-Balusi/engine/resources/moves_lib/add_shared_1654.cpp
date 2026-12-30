// effect_info 1654. Defeat attribution then next entrant's first actual move.
// BEFORE_SKILL_HIT is reached only after control checks. Keep attack damage.
#include "common.h"
namespace {
EffectResult suppressOnce(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(!used_skill_this_round(c,s) || !c->getPet(s).on_stage_storage.erase(165400))return EffectResult::kOk;
    c->rule_center_.grant_hit_invalid(1-s,-1,1654,int(HitInvalidMode::kEffectsOnly),1,
        !selected_skill_is_attack(c,s),EffectScope::ON_STAGE,0,1,c->roundCount);
    return EffectResult::kOk;
}
EffectResult onKill(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    c->event_center_.register_watcher(EventType::EVENT_DEATH,s,c->roundCount,1,false,
        [s,t](BattleContext* b,const BattleEvent& death){
            if(death.target!=t || death.actor!=s || death.slot!=b->on_stage[t])return;
            b->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,b->roundCount,0,false,
                [t,epoch=b->watcher_valid_id[t]](BattleContext* x,const BattleEvent& e){
                    if(e.actor!=t || x->watcher_valid_id[t]!=epoch+1)return;
                    x->getPet(t).on_stage_storage[165400]=true;
                    for(auto st:{State::BATTLE_FIRST_BEFORE_SKILL_HIT,State::BATTLE_SECOND_BEFORE_SKILL_HIT}){
                        Effect effect(1654,0,t,-1,EffectArgs(std::vector<int>{t,1-t}),suppressOnce);
                        auto ce=std::make_unique<ContinuousEffect>(effect,st,t,-1,x->roundCount);
                        ce->source_id_=1654;
                        x->register_skill_effect(st,t,std::move(ce));
                    }
                },WatcherScope::ON_STAGE,b->watcher_valid_id[s],1654);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1654);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1654,onKill)
