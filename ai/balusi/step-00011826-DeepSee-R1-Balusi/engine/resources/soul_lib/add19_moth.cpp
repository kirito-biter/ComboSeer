// 2519 首攻与首次受攻分别按登场周期计，渐烬和天烬海见 effect_des。
#include "common.h"
#include "../add19_state.h"
#include <primitives/battle_primitives.h>
namespace {
using namespace add19;
EffectResult moth_enter(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner;
    track_team(c,s);
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.used_attribute||!onstage_has_soul_mark(b,s,2519))return;
            auto& p=b->getPet(s);
            int t=1-s;
            if(e.actor==s){
                if(b->is_immune(t,ImmunityType::PINK_DAMAGE,b->currentState))set(p,"渐烬·无时点",1);
                if(any_int_or(b->plugin_storage[992519000+s])==b->watcher_valid_id[s]&&!count(p,"渐烬·无时点"))return;
                b->plugin_storage[992519000+s]=b->watcher_valid_id[s];
                if(count(p,"告天堂的残灰"))sea_change(b,s,2);
                else if(!count(p,"渐烬·耗尽")){
                    int cap=5;
                    for(int i:{0,1})for(const auto& q:b->seerRobot[i].elfPets)if(q.id>0&&q.hp<=0)cap+=5;
                    int old=count(p,"渐烬");
                    if(old<cap){set(p,"渐烬",old+1);b->ws.damage_add_pct[s]+=10;}
                }
                g_core->drain_hp(b,s,t,3);
            }else if(any_int_or(b->plugin_storage[992519010+s])!=b->watcher_valid_id[s]){
                b->plugin_storage[992519010+s]=b->watcher_valid_id[s];
                b->ws.damage_reduce_add[s][0]+=50;
                int j=b->roundChoice[t][1];
                if(j>=0&&j<5&&g_core->restraint_multiplier(b->getPet(t).skills[j].element,p.elementalAttributes.data())<1)
                    g_core->seal_skill(b,s,t,2519,true,false,1,0,true,-1,EffectScope::ON_STAGE,false,100,false);
            }
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2519);
    c->event_center_.register_watcher(EventType::EVENT_HP_EXHAUSTED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            auto& p=b->getPet(s);
            int n=count(p,"渐烬");
            if(e.target!=s||!n)return;
            set(p,"渐烬",0);
            set(p,"渐烬·耗尽",1);
            sea_change(b,s,n);
            if(b->is_immune(s,ImmunityType::HEAL_BLOCK,b->currentState))return;
            if(g_core->revive_pet(b,s,b->on_stage[s],resolve_pet_max_hp(p))>0){
                g_core->dispel_active_anomalies(b,s);
                g_core->clear_stat_drops(b,s);
                g_core->seal_skill(b,s,1-s,2519,false,true,1,0,true,-1,EffectScope::ON_STAGE,false,100,false);
            }
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2519);
    return EffectResult::kOk;
}
EffectResult embers(BattleContext* c,const SoulNodeArgs& a){
    int n=count(c->getPet(a.owner),"渐烬");
    c->ws.damage_add_pct[a.owner]+=10*n;
    c->ws.preemptive_level[a.owner]+=n/5;
    return EffectResult::kOk;
}
EffectResult sea(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot<0||a.host_slot>=6)return EffectResult::kOk;
    int n=sea_level(c,a.owner);
    if(!n)return EffectResult::kOk;
    for(int s:{0,1}){
        if(c->getPet(s).hp<=0)continue;
        int burn=int(AbnormalStatusId::Burn);
        if(g_core->has_active_anomaly(c,s,burn))
            g_core->set_abnormal_status_end_round(c,s,burn,1+g_core->get_abnormal_status_end_round(c,s,burn));
    }
    if(c->on_stage[a.owner]!=a.host_slot)sea_change(c,a.owner,-1);
    return EffectResult::kOk;
}
SOUL_PROGRAM(2519,{SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&moth_enter,false,false,SoulScope::STAGE,true),
                   SOUL_NODE(State::BATTLE_FIRST_MOVE_RIGHT,&embers,false,false,SoulScope::STAGE,true),
                   SOUL_NODE(State::BATTLE_OLD_ROUND_END_1,&sea,false,false,SoulScope::ROSTER,true)})
}
