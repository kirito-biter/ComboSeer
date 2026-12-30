// effect_icon 2432 + effect_des 298、304。第五技能在判无效之前放行，用技后关闭。
#include "common.h"
#include "../absorb.h"
#include <effects/add18_round_start.h>
namespace {
constexpr int openKey=4816180;
bool isOpen(BattleContext* c,int s){
    return any_int_or(c->plugin_storage[openKey+s])!=0;
}
EffectResult configureEve(BattleContext* c,const EffectArgs& a){
    const int s=resolve_owner_from_args(c,a);
    // 全队只有一台。关闭只暂停封招和恢复，回合开始的优先级与开关无关。
    if(!c->is_boss_challenge)c->plugin_storage[round_start_order::key+s]=1;
    return EffectResult::kOk;
}
EffectResult openEve(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    c->plugin_storage[openKey+s]=1;
    if(c->plugin_storage.count(openKey+2+s))return EffectResult::kOk;
    c->plugin_storage[openKey+2+s]=1;
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor>=0&&e.actor<2&&b->roundChoice[e.actor][1]==4)b->plugin_storage[openKey+s]=0;
        },WatcherScope::TEAM,0,2432);
    return EffectResult::kOk;
}
EffectResult startEve(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    if(!isOpen(c,s))return EffectResult::kOk;
    // 共振器绑定己方，沸涌和反噬只结算在场的伊芙。
    if(c->on_stage[s]==a.int_args[2]){
        int n=c->abnormal_status_end_round[s][36]-c->roundCount;
        if(n>0)g_core->set_anomaly_rounds(c,s,36,n+2);
        else g_core->apply_anomaly(c,s,36,2,s);
        if(c->abnormal_status_end_round[s][36]-c->roundCount>3)g_core->deal_true_damage(c,s,300,s);
    }
    for(int u:{s,1-s}){
        c->rule_center_.grant_seal(s,-1,24320+u,u,SealKind::SEAL_ALL,0,1,false,EffectScope::TEAM,
            [s](BattleContext* b,int user,int,bool){
                return isOpen(b,s)&&b->roundChoice[user][1]!=4;
            },c->round_effect_valid_id[s],false,c->roundCount);
    }
    return EffectResult::kOk;
}
EffectResult endEve(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),t=1-s;
    if(!isOpen(c,s))return EffectResult::kOk;
    auto& p=c->getPet(s);
    int points=0;
    for(int i=0;i<5;++i)if(p.skills[i].id>0&&p.skills[i].pp==0)
        points+=g_core->pp_restore_slot(c,s,c->on_stage[s],i);
    if(points){
        for(int i=0;i<6;++i){
            int level=c->ability_levels[t][i];
            if(level>0)g_core->stat_drop(c,t,i,level*2,s);
        }
        absorb_hp::take(c,s,t,50*points,DamageKind::FIXED);
        p.shield_bank_.add(ShieldBank::kSoulShieldPriority,50*points,2432,0);
        p.hood_bank_.add(ShieldBank::kSoulShieldPriority,50*points,2432,0);
    }
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2432,{
 SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,&configureEve,false,true,SoulScope::ROSTER,true),
 SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,&openEve,false,false,SoulScope::STAGE,true),
 SoulMarkNodeRef(State::BATTLE_ROUND_START,&startEve,false,false,SoulScope::ROSTER,true),
 SoulMarkNodeRef(State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END,&endEve,false,false,SoulScope::STAGE,true)})
STATE_DISPLAY(4816180,"赛博共振器甲","bool")
STATE_DISPLAY(4816181,"赛博共振器乙","bool")
