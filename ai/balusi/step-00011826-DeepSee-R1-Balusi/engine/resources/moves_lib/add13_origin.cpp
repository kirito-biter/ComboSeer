// effect_info 2542/2543。https://wiki.biligame.com/seer/精灵:4187
#include "common.h"
namespace {
constexpr int source=2542;
void guard(BattleContext* c,int s,int turns,int status){
    auto& bag=c->getPet(s).on_stage_storage;
    if(bag.count(source))return;
    bag[source]=1;
    c->event_center_.register_watcher(EventType::EVENT_ANOMALY_APPLIED,s,c->roundCount,0,false,
        [s,turns,status](BattleContext* b,const BattleEvent& e){
            if(e.target!=s||e.amount==status||!b->getPet(s).shield_bank_.quantity_of(source))return;
            int id=e.amount;
            if(g_core->cure_anomalies(b,s,&id,1))g_core->apply_anomaly_raw(b,s,status,turns,s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],source);
}
EffectResult shield(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    auto& bank=c->getPet(s).shield_bank_;
    if(bank.quantity_of(source))bank.refresh_source(source,a.int_args[2]);
    else bank.add(0,a.int_args[2],source,0);
    auto& st=c->getPet(s).soulmark_storage;
    st[254201]=a.int_args[3];st[254202]=a.int_args[4];
    guard(c,s,a.int_args[3],a.int_args[4]);
    return EffectResult::kOk;
}
EffectResult relay(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],slot=c->on_stage[s];
    auto& bag=c->getPet(s).on_stage_storage;
    if(bag.count(2543))return EffectResult::kOk;
    bag[2543]=1;
    c->getPet(s).soulmark_storage[2543]=c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s,slot](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s||b->prev_on_stage_slot[s]!=slot)return;
            auto& old=b->seerRobot[s].elfPets[slot];
            auto& st=old.soulmark_storage;
            b->event_center_.remove_watcher(any_int_or(st[2543]));
            int left=old.shield_bank_.quantity_of(source);
            if(left>0){
                old.shield_bank_.refresh_source(source,0);
                b->getPet(s).shield_bank_.add(0,left,source,0);
                guard(b,s,any_int_or(st[254201]),any_int_or(st[254202]));
            }
        },WatcherScope::TEAM);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2542,shield)
SKILL_EFFECT(2543,relay)
