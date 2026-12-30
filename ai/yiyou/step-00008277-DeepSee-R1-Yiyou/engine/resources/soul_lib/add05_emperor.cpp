// effect_icon 2057，effect_des 187、188。回合初快照；两种倒计时分开。
// https://wiki.biligame.com/seer/始皇帝·嬴政
#include "pets_a_stage.h"
#include "../add05_emperor.h"
namespace {
using namespace add05;
using Node=const SoulNodeArgs&;
EffectResult history(C c,Node a){
    int s=a.owner;
    c->event_center_.register_watcher(EventType::EVENT_SWAP,s,c->roundCount,0,false,
        [s,slot=a.host_slot](C b,const BattleEvent& e){
            if(e.actor!=s)val(b->seerRobot[s].elfPets[slot],add05::swap)=b->roundCount+1;
        },WatcherScope::TEAM,0,2057);
    return ok;
}
// 双方先装好固有免疫，再执行有房主顺序的首次登场施加。
EffectResult innate(C c,Node a){
    immune(c,a.owner,ImmunityType::ANOMALY,205710,0,1ULL<<31);
    return ok;
}
EffectResult entry(C c,Node a){
    int s=a.owner;
    if(!value(c,s,seen)){
        value(c,s,seen)=1;
        g_core->apply_anomaly_checked(c,1-s,31,random_anomaly_duration(),s,100,ChanceSource::SoulMark);
    }
    int prev=value(c,s,add05::swap);
    // 嬴政 S1-2：永昌玺离场清空。用本次登场数覆盖上次持有数。
    value(c,s,seal)=prev>0&&prev==c->roundCount?4:2;
    c->event_center_.register_watcher(EventType::EVENT_OPPONENT_DEFEATED,s,c->roundCount,0,false,
        [s](C b,const BattleEvent& e){
            if(e.actor!=s||e.target==s)return;
            value(b,s,seal)=0;
            if(value(b,s,decree,true)){value(b,s,decree,true)=0;penalty(b,s);}
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2057);
    return ok;
}
EffectResult start(C c,Node a){
    int s=a.owner,n=value(c,s,seal);
    const auto& db=c->getPet(s).soulMark.args.owned_int_args;
    value(c,s,snapshot,true)=n;
    // 1906 重复选择走正式的技能无效分支，不能留下第二次攻击的红伤。
    const auto* chosen=selected(c,s);
    if(chosen&&chosen->id==36392&&value(c,s,spent))
        c->grant_skill_invalid(s,s,a.host_slot,1906,SealKind::SEAL_ATTACK,0,1,false);
    c->ws.damage_add_pct[s]+=n*db.at(0);
    if(n>=4){
        uint64_t mask=0;
        for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i)
            if(abnormal_status_kind(static_cast<AbnormalStatusId>(i))==AbnormalStatusKind::Control)mask|=1ULL<<i;
        immune(c,s,ImmunityType::ANOMALY,205711,1,mask);
    }
    if(n>=5){
        // 两方技能都完成先制登记后封顶，保留低于自身的先制与同级速度比较。
        auto st=State::BATTLE_FIRST_MOVE_RIGHT;
        Effect e(2057,0,s,0,EffectArgs({s}),[](C b,Arg p){
            int side=p.int_args[0];
            auto& level=b->ws.preemptive_level;
            level[1-side]=std::min(level[side],level[1-side]);
            return ok;
        });
        auto node=std::make_unique<ContinuousEffect>(e,st,1,1,c->roundCount);
        c->passive_effects.register_effect(st,1,std::move(node),c->round_effect_valid_id[1]);
    }
    if(n==6){
        c->rule_center_.grant_switch_lock(s,2057,1-s,1,c->roundCount+1);
        if(!value(c,s,crowned,true)){
            value(c,s,crowned,true)=1;
            value(c,s,throne,true)=6;
        }
    }
    if(value(c,s,throne,true)&&attack(c,s)){
        c->ws.must_hit_grant[s]=true;
        c->ws.must_crit[s]=true;
    }
    return ok;
}
EffectResult strike(C c,Node a){
    int s=a.owner,n=value(c,s,snapshot,true);
    if(!used(c,s)||!attack(c,s))return ok;
    const auto& db=c->getPet(s).soulMark.args.owned_int_args;
    if(n>=2)g_core->deal_pink_damage(c,1-s,n*db.at(1),DamageKind::FIXED,s);
    if(value(c,s,throne,true))g_core->deal_true_damage(c,1-s,db.at(4),s);
    return ok;
}
EffectResult settle(C c,Node a){
    int s=a.owner;
    const auto& db=c->getPet(s).soulMark.args.owned_int_args;
    gain(c,s,used(c,1-s)?-1:1);
    if(value(c,s,snapshot,true)>=3&&c->getPet(s).hp>0){
        g_core->heal_amount(c,s,db.at(2));
        g_core->pp_restore(c,s,db.at(3),true);
    }
    return ok;
}
EffectResult count_down(C c,Node a){
    int s=a.owner;
    auto& d=value(c,s,decree,true);auto& k=value(c,s,throne,true);
    bool expire=d&&!--d;
    if(k&&!--k)expire=true;
    if(expire)penalty(c,s);
    return ok;
}
#define AT05(when,fn) SOUL_NODE(State::when,&pets_a::on_stage<fn>,false,false,SoulScope::STAGE,true)
SOUL_PROGRAM(2057,{SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&history,true,false,SoulScope::ROSTER,true),
    SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&pets_a::on_stage<innate>,false,true,SoulScope::STAGE,true),
    AT05(OPERATION_ENTER_EXIT_STAGE,entry),AT05(BATTLE_ROUND_START,start),
    AT05(BATTLE_FIRST_AFTER_ACTION,strike),AT05(BATTLE_SECOND_AFTER_ACTION,strike),
    AT05(BATTLE_ROUND_END,settle),AT05(BATTLE_ROUND_REDUCTION_NEW_ROUND_END,count_down)})
}
