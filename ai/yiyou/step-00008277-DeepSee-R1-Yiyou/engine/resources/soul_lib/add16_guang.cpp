#include "common.h"
#include "../add16_blade.h"
namespace {
using namespace blade16;
EffectResult enter(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    c->getPet(s).soulmark_storage.try_emplace(form,219);
    c->event_center_.register_watcher(EventType::EVENT_OPPONENT_DEFEATED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s||e.target!=1-s)return;
            auto& v=b->getPet(s).soulmark_storage;
            v[until]=b->roundCount+3;
            v[last]=b->ws.round_taken_attack_damage[1-s];
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2116);
    c->event_center_.register_watcher(EventType::EVENT_SWAP,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor==1-s&&any_int_or(b->getPet(s).soulmark_storage[form])==221)
                g_core->apply_anomaly(b,1-s,fierce(b,s)?6:28,random_anomaly_duration(),s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2116);
    return EffectResult::kOk;
}
EffectResult start(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    c->ws.must_crit[s]=true;
    if(any_int_or(c->getPet(s).soulmark_storage[form])==219)
        c->ws.cached_crit_damage[s]+=fierce(c,s)?100:50;
    return EffectResult::kOk;
}
EffectResult floor_hit(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(any_int_or(c->getPet(s).soulmark_storage[form])==220){
        auto& w=c->ws;
        auto natural=g_core->restraint_multiplier(w.skill_element_view[s],w.view_elementalAttributes[1-s]);
        w.restraint_view[s]=std::max(natural,fierce(c,s)?2.:1.);
    }
    return EffectResult::kOk;
}
EffectResult after(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(fierce(c,s)&&c->getPet(1-s).hp>0&&c->skill_use_seq[s]>c->ws.skill_use_seq_round_start[s]
       &&c->ws.skill_type_view[s]!=int(SkillType::Attribute)){
        int n=any_int_or(c->getPet(s).soulmark_storage[last]);
        if(n>0)g_core->deal_true_damage(c,1-s,n,s);
    }
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2116,{SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,enter),
    SoulMarkNodeRef(State::BATTLE_ROUND_START,start),
    SoulMarkNodeRef(State::BATTLE_FIRST_SKILL_EFFECT,floor_hit),
    SoulMarkNodeRef(State::BATTLE_SECOND_SKILL_EFFECT,floor_hit),
    SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION,after),
    SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION,after)})
