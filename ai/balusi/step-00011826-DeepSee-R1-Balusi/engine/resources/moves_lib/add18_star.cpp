// effect_info 1887–1896、1811，选择时只改先制和替换来源，命中/无效各走自己的事件。
#include "common.h"
#include "../add18_star.h"
namespace {
using namespace star18;
EffectResult starPriority(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(grade(c,s))++c->ws.preemptive_level[s];
    return EffectResult::kOk;
}
EffectResult starLayer(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    shield(c,s,read(c->getPet(s),layers)+a.int_args[2]);
    return EffectResult::kOk;
}
EffectResult starFatigue(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],chance=a.int_args[2],status=a.int_args[3],amount=a.int_args[4];
    for(auto t:{EventType::EVENT_SKILL_INVALID,EventType::EVENT_HIT})
        c->event_center_.register_watcher(t,s,c->roundCount,1,false,[=](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s||b->ws.hit_invalid_detected[s])return;
            bool invalid=t==EventType::EVENT_SKILL_INVALID;
            auto r=g_core->apply_anomaly_checked(b,1-s,invalid?7:status,random_anomaly_duration(),s,invalid?100:chance,ChanceSource::Skill);
            if(invalid||(r!=ApplyAnomalyResult::SUCCESS&&r!=ApplyAnomalyResult::DURATION_EXTENDED&&r!=ApplyAnomalyResult::REPLACED_EXISTING))
                g_core->deal_true_damage(b,1-s,invalid?400:amount,s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1889);
    return EffectResult::kOk;
}
EffectResult starBoost(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],n=a.int_args[2]*(current(c,s)>=0?2:1);
    for(int i=0;i<6;++i)g_core->stat_change(c,s,i,n);
    return EffectResult::kOk;
}
EffectResult starFloor(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    constexpr double floor[]={1,1.25,1.5,2};
    auto& w=c->ws;
    double base=w.restraint_view[s]>=0?w.restraint_view[s]:g_core->restraint_multiplier(w.skill_element_view[s],w.view_elementalAttributes[1-s]);
    w.restraint_view[s]=std::max(base,floor[grade(c,s)]);
    return EffectResult::kOk;
}
EffectResult starParse(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s,i=current(c,s);
    if(i>=0)g_core->pp_zero_slot(c,t,i,s);
    else if(c->roundChoice[t][0]==1){
        int k=c->roundChoice[t][1];
        if(analyze(c,s,k)&&!executed_skill_this_round(c,t))
            g_core->seal_skill(c,s,t,1896,true,true,1,1,false,-1,EffectScope::ON_STAGE,false,100,false);
    }
    return EffectResult::kOk;
}
EffectResult starRepeat(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],code=read(c->getPet(s),parsed)-1;
    auto* source=code>=0 ? &c->seerRobot[1-s].elfPets[code/5].skills[code%5] : nullptr;
    bool copy=source&&source->id!=36303;
    bool attr=copy&&source->type==SkillType::Attribute;
    if(copy){
        c->ws.skill_effect_source[s]={true,1-s,code%5,code/5};
        if(!attr)c->ws.damage_add_pct[s]+=50;
    }
    if(!copy||attr)c->event_center_.register_watcher(EventType::EVENT_HIT,s,c->roundCount,1,false,
        [s,attr](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s||b->ws.hit_invalid_detected[s])return;
            if(attr){
                for(int k=0;k<5;++k)if(k!=b->roundChoice[s][1])g_core->pp_restore_points(b,s,k,1);
            }else{
                g_core->deal_true_damage(b,1-s,300,s);
                g_core->heal_amount(b,s,300);
            }
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1894);
    return EffectResult::kOk;
}
EffectResult starKill(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],n=a.int_args[2];
    c->event_center_.register_watcher(EventType::EVENT_OPPONENT_DEFEATED,s,c->roundCount,1,false,
        [s,n](BattleContext* b,const BattleEvent& e){
            if(e.actor==s)b->grant_immunity(s,ImmunityType::BREAK,coverage_all(),0,n,1811,false,EffectScope::ON_STAGE,0,1811);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1811);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1887,starPriority)
SKILL_EFFECT(1888,starLayer)
SKILL_EFFECT(1889,starFatigue)
SKILL_EFFECT(1891,starBoost)
SKILL_EFFECT(1893,starFloor)
SKILL_EFFECT(1894,starRepeat)
SKILL_EFFECT(1896,starParse)
SKILL_EFFECT(1811,starKill)
