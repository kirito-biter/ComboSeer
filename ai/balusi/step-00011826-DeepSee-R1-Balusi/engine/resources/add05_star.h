#pragma once
#include "add05_rules.h"
#include "add16_orders.h"
#include "moves_lib/foe_bound.h"
// effect_des 406–408。额外行动的技能身份在声明时确定。
namespace star05 {
using namespace add05;
constexpr int chanceEnd=90301,chanceUses=90302,fullUses=90303,critUses=90304,
              pending=90305,priority=90306,reduce=90307,fullPower=90308,
              epoch=90309,bonus=90310,amp=90311,boost=90312,attackBonus=90314;
inline int& stage(C c,int s,int key){return value(c,s,key,true);}
inline void arm(C c,int s,int move){
    if(!used(c,s))return;
    int& twice=stage(c,s,chanceUses);
    int& full=stage(c,s,fullUses);
    int pct=50;
    if(stage(c,s,chanceEnd)>c->roundCount&&stage(c,s,epoch)==c->round_effect_valid_id[s]&&
       stage(c,s,bonus)<=c->roundCount)pct+=20;
    if(twice){pct*=2;--twice;}
    // 1098 / 星皇 M1-1：快照仅决定本击。暴击刷新的是后续两次攻击二段。
    const bool refresh=move==30381&&c->crit_happened[s];
    stage(c,s,fullPower)=full>0;
    if(refresh)full=2;
    if(move==25295&&c->ws.skill_exec_result[s]==SkillExecResult::HIT)twice=2;
    if(c->getPet(1-s).hp<=0||!g_core->roll_native_percent(c,ChanceSiteKind::SoulMark,903,0,s,s,std::min(100,pct)))return;
    stage(c,s,pending)=move;
    c->declare_extra_action(s);
}
inline void silence_defeat(C c,int s,int t){
    // 二段红伤或圣世惩杀的二段粉伤致死共用此处。
    orders16::reset_after_wrath(c->getPet(t));
    if(!c->is_defeat_effects_suppressed(t)){
        c->set_defeat_effects_suppressed(t,true);
        c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
            [t,slot=c->on_stage[t]](C b,const BattleEvent& e){
                if(e.actor==t&&b->on_stage[t]!=slot)b->set_defeat_effects_suppressed(t,false);
            },WatcherScope::TEAM,0,903);
    }
}
inline void wrath(C c,int s){
    int t=1-s,move=stage(c,s,pending);
    stage(c,s,pending)=0;
    if(!move||c->getPet(t).hp<=0)return;
    auto skill=selected(c,s);
    // 406 按威力重算，不把原招的结算伤害简单除二。追加段不再发受击事件。
    if(skill&&skill->power>0){
        // 星皇篇 39、181。追加段独立按面板重算，首段的烧伤减半不带过来。
        int power=skill->power;
        if(!stage(c,s,fullPower))power/=2;
        // 只在真正打出攻击二段时扣。第五本次暴击新发的次数从下一招起算。
        else if(!(move==30381&&c->crit_happened[s]))--stage(c,s,fullUses);
        int amount=g_core->extra_attack_damage(c,s,*skill,power,stage(c,s,attackBonus));
        auto& hp=c->getPet(t).hp;
        hp=std::max(0,hp-std::max(0,amount));
        if(!hp){
            c->last_damage_actor[t][c->on_stage[t]]=s;
            silence_defeat(c,s,t);
            return;
        }
    }
    switch(move){
    case 30376:
        if(!up(c,t)){
            g_core->deal_pink_damage(c,t,maximum(c,t)/3,DamageKind::PERCENT_VALUE,s);
            if(c->getPet(t).hp<=0)silence_defeat(c,s,t);
        }
        break;
    case 25294:
        c->grant_immunity(s,ImmunityType::BREAK,coverage_all(),0,2,90313,false,EffectScope::ON_STAGE,0,1095);
        stage(c,s,priority)=c->roundCount+3;
        break;
    case 25295:
        stage(c,s,amp)=c->roundCount+3;
        stage(c,s,reduce)=2;
        break;
    case 30380:{
        auto r=g_core->apply_anomaly_checked(c,t,20,random_anomaly_duration(),s,50,ChanceSource::Skill);
        if(r!=ApplyAnomalyResult::SUCCESS&&r!=ApplyAnomalyResult::REPLACED_EXISTING&&r!=ApplyAnomalyResult::DURATION_EXTENDED)
            foe_bound::in_rounds(c,s,1097,SealKind::SEAL_ATTRIBUTE,2,true);
        break;
    }
    case 30381:stage(c,s,boost)=2;break;
    }
}
}
