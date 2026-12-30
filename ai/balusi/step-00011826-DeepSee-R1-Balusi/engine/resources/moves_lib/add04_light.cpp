// 3311. effect_des 597, effect_info 2468,2603,2610–2618,2620–2621. See docs/add-04.md.
#include "common.h"
#include "add09_carrier.h"
#include "foe_bound.h"
#include "../add04_light.h"
namespace {
using namespace light04;
constexpr auto ok=EffectResult::kOk;
template<int id> EffectResult first(BattleContext* c,const EffectArgs& a){
    auto& p=c->getPet(a.int_args[0]);
    if(p.soulmark_storage.emplace(3311000+id,true).second)gain(p,2);
    return ok;
}
EffectResult cleanse(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],n=0;
    for(int t:{s,1-s}){
        n+=g_core->clear_stat_boosts_as(c,t,s);
        n+=g_core->clear_stat_drops(c,t);
    }
    if(n){
        // 2612 附伤先于红伤。仅在这一击耗尽体力时补记击败方，
        // 2620 仍等死亡结算，免死或复活不会提前加层。
        const int t=1-s,slot=c->on_stage[t];
        const int before=c->getPet(t).hp;
        g_core->deal_pink_damage(c,t,n/a.int_args[2]*a.int_args[3],DamageKind::FIXED,s);
        if(before>0 && c->seerRobot[t].elfPets[slot].hp<=0)
            c->last_damage_actor[t][slot]=s;
    }
    return ok;
}
EffectResult restore(BattleContext* c,const EffectArgs& a){
    auto x=a.int_args;int s=x[0];auto& p=c->getPet(s);
    int h=p.numericalBase[NumericalPropertyIndex::HP];
    if(p.hp<h)g_core->heal_amount(c,s,h/x[2]*(p.hp*x[3]<h?2:1));
    else for(int i=0;i<6;++i){
        auto& q=c->seerRobot[s].elfPets[i];
        if(i!=c->on_stage[s]&&q.hp>0)q.hp=std::min(q.hp+x[4],int(q.numericalBase[NumericalPropertyIndex::HP]));
    }
    return ok;
}
EffectResult floor180(BattleContext* c,const EffectArgs& a){
    c->ws.damage_floor[a.int_args[0]]=180;
    return ok;
}
EffectResult evadeTick(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    c->ws.dodge_rate[s]=std::max(c->ws.dodge_rate[s],a.int_args[1]/100.f);
    return ok;
}
EffectResult evade(BattleContext* c,const EffectArgs& a){
    auto x=a.int_args;int s=x[0],status=x[4];
    int start=register_round_effect(c,State::BATTLE_ROUND_START,s,2615,x[2],{s,x[3]},evadeTick);
    if(start==c->roundCount)evadeTick(c,EffectArgs(std::vector<int>{s,x[3]}));
    int epoch=c->round_effect_valid_id[s];
    c->event_center_.register_watcher(EventType::EVENT_HIT,s,start,x[2],false,
        [s,status,epoch](BattleContext* b,const BattleEvent& e){
            if(e.target==s && e.actor==1-s && b->round_effect_valid_id[s]==epoch && executed_skill_is_attack(b,1-s))
                g_core->apply_anomaly(b,1-s,status,random_anomaly_duration(),s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s]);
    return ok;
}
EffectResult fear(BattleContext* c,const EffectArgs& a){
    auto x=a.int_args;int s=x[0],t=x[1];
    auto r=g_core->apply_anomaly_checked(c,t,x[3],random_anomaly_duration(),s,x[2],ChanceSource::Skill);
    if(!anomaly_triggered(r))
        foe_bound::in_rounds(c,s,2616,SealKind::SEAL_ATTRIBUTE,x[4],true); //
    return ok;
}
EffectResult boost(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],n=a.int_args[2];
    if(c->has_any_active_abnormal_status(s)||c->has_any_active_abnormal_status(1-s)){
        n*=2;g_core->dispel_active_anomalies(c,s);
    }
    all_stats_up(c,s,n);
    return ok;
}
EffectResult kill(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    c->event_center_.register_watcher(EventType::EVENT_DEATH,s,c->roundCount,1,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor==s&&e.target==1-s)gain(b->getPet(s),2);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s]);
    return ok;
}
EffectResult priority(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];auto& p=c->getPet(s);
    bool farewell=selected(c,s,2468),song=selected(c,s,2603);
    if(farewell && read(p,unlocked)>=4 && is_predator(c,s))
        ++c->ws.preemptive_level[s];
    if((song||farewell) && (read(p,divine)||p.elementalAttributes[0]==223)){
        c->ws.skill_element_grant_valid[s]=true;
        c->ws.skill_element_grant[s][0]=223;c->ws.skill_element_grant[s][1]=0;
        if(song)c->ws.priority_nullified[1-s]=true;
    }
    return ok;
}
EffectResult divineSong(BattleContext* c,const EffectArgs& a){return priority(c,a);}
EffectResult divineFarewell(BattleContext* c,const EffectArgs& a){return priority(c,a);}
void lethal(BattleContext* c,int s,int slot,int){
    if(!c->plugin_storage.emplace(3311062+s,true).second)return;
    for(auto& entry:plugin_reg::carry_effects())if(entry.effect_id==807)entry.fn(c,s,slot,807);
    c->event_center_.register_watcher(EventType::EVENT_HP_EXHAUSTED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target!=s)return;
            auto& p=b->getPet(s);
            for(auto& sk:p.skills)if(has(sk,2610)){gain(p,1);break;}
        },WatcherScope::TEAM);
}
// 各层按原招的顺序复用技能插件，击败判定推迟到红伤落地。
EffectResult inheritOne(BattleContext* c,const EffectArgs& a){
    for(auto& e:plugin_reg::skill_effects())if(e.id==a.int_args[2]){
        std::vector<int> args{a.int_args[0],a.int_args[1]};
        args.insert(args.end(),a.int_args+3,a.int_args+a.int_count);
        return e.fn(c,EffectArgs(std::move(args)));
    }
    throw std::logic_error("2468 inherited skill effect unavailable");
}
EffectResult farewell(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];auto& p=c->getPet(s);int n=read(p,unlocked);
    auto invoke=[&](int id,std::initializer_list<int> args){
        std::vector<int> v{s,1-s,id};v.insert(v.end(),args);
        if(id==1128){
            State st=c->is_second_mover(s)?State::BATTLE_SECOND_AFTER_ACTION:State::BATTLE_FIRST_AFTER_ACTION;
            register_round_effect(c,st,s,2468,1,std::move(v),inheritOne);
        }else inheritOne(c,EffectArgs(std::move(v)));
    };
    if(n>=1){ // moves.id 16684
        constexpr int power[]={90,150,0,80,150,90,160};
        int total=0;for(int i=0;i<n;++i)total+=power[i];
        c->ws.skill_power_view[s]=total/4;
        invoke(48,{2});
        invoke(33,{});
    }
    if(n>=2){ // moves.id 16688
        invoke(609,{7});
    }
    if(n>=3){ // moves.id 23771
        invoke(433,{3,1,0,0,0,1,1});
        invoke(491,{2,50});
        invoke(690,{3});
    }
    if(n>=4){ // moves.id 17908
        invoke(807,{});
        invoke(776,{2});
    }
    if(n>=5){ // moves.id 17955
        invoke(125,{2,250});
        invoke(626,{1,1});
    }
    if(n>=6){ // moves.id 30466
        invoke(1124,{2,100});
        invoke(48,{3});
    }
    if(n>=7){ // moves.id 30469
        invoke(679,{3});
        invoke(523,{1,0,0,0,0,0});
        invoke(1128,{1});
    }
    return ok;
}
}
SKILL_EFFECT(2603,divineSong)
SKILL_EFFECT(2610,divineFarewell)
CARRY_EFFECT(2610,lethal)
static EffectResult once2611(BattleContext* c,const EffectArgs& a){return first<2611>(c,a);}
SKILL_EFFECT(2611,once2611)
static EffectResult once2617(BattleContext* c,const EffectArgs& a){return first<2617>(c,a);}
SKILL_EFFECT(2617,once2617)
static EffectResult once2618(BattleContext* c,const EffectArgs& a){return first<2618>(c,a);}
SKILL_EFFECT(2618,once2618)
SKILL_EFFECT(2612,cleanse)
SKILL_EFFECT(2613,restore)
SKILL_EFFECT(2614,floor180)
SKILL_EFFECT(2615,evade)
SKILL_EFFECT(2616,fear)
SKILL_EFFECT(2620,kill)
SKILL_EFFECT(2621,boost)
SKILL_EFFECT(2468,farewell)
STATE_DISPLAY(3311062,"致死监听甲","bool")
STATE_DISPLAY(3311063,"致死监听乙","bool")
