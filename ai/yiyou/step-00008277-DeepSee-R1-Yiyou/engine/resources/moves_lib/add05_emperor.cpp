// 1899–1906。按 effect_info 和选择期路由，天下一国的吸取用获得后的玺数。
// https://wiki.biligame.com/seer/始皇帝·嬴政
#include "common.h"
#include "../add05_emperor.h"
namespace {
using namespace add05;
EffectResult order(C c,Arg a){
    int s=a.int_args[0];
    c->ws.preemptive_level[s]+=value(c,s,seal);
    return ok;
}
EffectResult command(C c,Arg a){
    int s=a.int_args[0],t=1-s;
    if(!(c->has_round_effects(t)||c->rule_center_.has_round_type(t)))gain(c,s,a.int_args[3]);
    else if(g_core->break_round_effects(c,t)==BreakResult::SUCCESS)
        g_core->apply_anomaly(c,t,a.int_args[2],random_anomaly_duration(),s);
    return ok;
}
EffectResult rise(C c,Arg a){
    int s=a.int_args[0],n=a.int_args[2]*(value(c,s,seal)>=a.int_args[3]?2:1);
    for(int i=0;i<6;++i)g_core->stat_change(c,s,i,n);
    return ok;
}
EffectResult acquire(C c,Arg a){gain(c,a.int_args[0],a.int_args[2]);return ok;}
EffectResult levy(C c,Arg a){
    int s=a.int_args[0];
    int n=value(c,s,seal)/a.int_args[2];
    // 1903 在 1902 获玺后计数。
    absorb(c,s,n*a.int_args[3]);
    return ok;
}
EffectResult punish(C c,Arg a){
    int s=a.int_args[0];
    if(up(c,1-s))c->ws.preemptive_level[s]+=3;
    return ok;
}
EffectResult pierce(C c,Arg a){
    int s=a.int_args[0];
    if(value(c,s,seal)>=3)c->ws.defense_ignore_pct[1-s]=std::max(c->ws.defense_ignore_pct[1-s],37);
    return ok;
}
EffectResult final_order(C c,Arg a){
    int s=a.int_args[0];
    if(value(c,s,spent))return ok;
    value(c,s,spent)=1;
    g_core->break_round_effects(c,1-s);
    auto& foe=c->getPet(1-s);
    const int broken=foe.shield_bank_.total()+foe.hood_bank_.total();
    foe.shield_bank_.clear();foe.hood_bank_.clear();
    if(broken>0)c->event_center_.emit(BattleEvent{EventType::EVENT_SHIELD_BROKEN,s,1-s,broken});
    g_core->heal_amount(c,s,maximum(c,s));
    for(int i=0;i<5;++i)g_core->pp_restore_slot(c,s,c->on_stage[s],i);
    value(c,s,seal)=6;
    value(c,s,decree,true)=7;
    return ok;
}
}
SKILL_EFFECT(1899,order)
SKILL_EFFECT(1900,command)
SKILL_EFFECT(1901,rise)
SKILL_EFFECT(1902,acquire)
SKILL_EFFECT(1903,levy)
SKILL_EFFECT(1904,punish)
SKILL_EFFECT(1905,pierce)
SKILL_EFFECT(1906,final_order)
