// effect_info 2167–2169，星执的记录来自 2234 开局唯一最高抗。
#include "foe_bound.h"
#include "use_window.h"
#include <abnormal-system/abnormal-types.h>
namespace {
int recorded(BattleContext* c,int s){
    return any_int_or(c->getPet(s).soulmark_storage[223401],-1);
}
bool control(int id){return id>=0 && is_control_abnormal_status(AbnormalStatusId(id));}
EffectResult change(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    int s=v[0],t=v[1],id=recorded(c,s);
    if(id<0)return EffectResult::kOk;
    if(g_core->dispel_active_anomalies(c,t)>0)
        g_core->apply_anomaly_raw(c,t,id,random_anomaly_duration(),s);
    if(control(id))g_core->drain_hp(c,s,t,v[2]);
    else foe_bound::in_rounds(c,s,2167,SealKind::SEAL_ATTRIBUTE,v[3]+!acting_side_is_first(c),true);
    return EffectResult::kOk;
}
EffectResult boost(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    int s=v[0],id=recorded(c,s);
    for(int i=0;i<6;++i)g_core->stat_change(c,s,i,v[2]*(control(id)?2:1));
    if(id>=0 && !control(id))
        c->grant_immunity(s,ImmunityType::STAT_CLEAR,coverage_all(),0,v[3],
            0,false,EffectScope::ON_STAGE,0,2169);
    return EffectResult::kOk;
}
EffectResult extra(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    int s=v[0],id=recorded(c,s);
    // 原文没有限定攻击技能：施放当回合这一下属性技也附加。
    if(!executed_skill_this_round(c,s))return EffectResult::kOk;
    if(id>=0 && !control(id))g_core->deal_true_damage(c,1-s,v[3],s);
    else{
        g_core->fixed_damage(c,1-s,v[3]);
        if(control(id))g_core->heal_amount(c,s,v[3]);
    }
    return EffectResult::kOk;
}
EffectResult window(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    // DES 313、蓓丽安特 M4-4：续开也在本次行动后触发，不能把旧窗首跳推后。
    for(auto st:{State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION})
        register_window_from_now(c,st,v[0],2168,v[2],{v[0],v[1],v[2],v[3]},extra);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2167,change)
SKILL_EFFECT(2168,window)
SKILL_EFFECT(2169,boost)
