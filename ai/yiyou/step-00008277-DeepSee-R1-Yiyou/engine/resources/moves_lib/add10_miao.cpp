// effect_info 2408、2409、2411、2413–2416。与 effect_icon 2478 共用精灵槽。
#include "common.h"
#include "limited_skill.h"
#include <primitives/battle_primitives.h>
namespace {
int mode(BattleContext* c,int s){return any_int_or(c->getPet(s).soulmark_storage[247807]);}
void lotus(BattleContext* c,int s,int i,int id){
    for(auto& p:c->seerRobot[s].elfPets)
        if(p.id==4872 && p.skills[i].id==(id==2415?29267:29268))
            p.soulmark_storage[id*100]=1;
}
EffectResult priority(BattleContext* c,const EffectArgs& a){
    ++c->ws.preemptive_level[a.int_args[0]];
    return EffectResult::kOk;
}
EffectResult protect(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],slot=c->on_stage[s];
    if(mode(c,s)==2)
        register_next_rounds_effect(c,State::BATTLE_FIRST_MOVE_RIGHT,s,2408,1,{s},priority);
    if(mode(c,s)==1){
        DeathInterceptor ic;
        ic.source_effect_id=2408;
        ic.owner=s;
        ic.sees_hp_consume=false;
        ic.fn=[s,slot,epoch=c->watcher_valid_id[s],spent=false](BattleContext* b,int side,int pos,int,DefeatCause cause)mutable{
            if(side!=s || pos!=slot || spent || cause!=DefeatCause::DAMAGE ||
               b->watcher_valid_id[s]!=epoch)return false;
            spent=true;
            b->getPet(s).hp=1;
            return true;
        };
        g_core->register_death_interceptor(c,ic);
    }
    return EffectResult::kOk;
}
EffectResult control(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],m=mode(c,s);
    if(m)g_core->apply_anomaly(c,1-s,m==1?7:6,random_anomaly_duration(),s);
    return EffectResult::kOk;
}
EffectResult refill(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    auto& p=c->getPet(s);
    for(auto& skill:p.skills)if(skill.pp>=skill.maxPP)return EffectResult::kOk;
    for(int i=0;i<5;++i)g_core->pp_restore_slot(c,s,c->on_stage[s],i);
    g_core->apply_anomaly(c,1-s,a.int_args[2],random_anomaly_duration(),s);
    return EffectResult::kOk;
}
// 技能 PP 在行动结束入口扣除，五槽均不满在扣费后核对。
EffectResult restore(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    auto st=acting_side_is_first(c)?State::BATTLE_FIRST_ACTION_END:State::BATTLE_SECOND_ACTION_END;
    Effect e(2413,0,s,0,EffectArgs(std::vector<int>{s,1-s,a.int_args[2]}),refill);
    auto ce=std::make_unique<ContinuousEffect>(e,st,s,1,c->roundCount);
    ce->source_id_=2413;
    c->register_skill_effect(st,s,std::move(ce));
    return EffectResult::kOk;
}
EffectResult after(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    int s=v[0],t=1-s;
    if(c->roundCount!=v[1])return EffectResult::kOk;
    if(v[2]==2414){
        if(c->ws.round_taken_attack_damage[t]<v[3])
            g_core->heal_amount(c,s,max_hp_of(c,s)*v[4]/100);
    }else if(c->getPet(t).hp>0){
        int m=mode(c,s);
        c->getPet(s).soulmark_storage[241100]=1;
        if(m){
            g_core->seal_skill(c,s,t,2411,m==1,m==2,0,2+!acting_side_is_first(c),
                true,-1,EffectScope::ON_STAGE,false,100,false);
            limited_skill::watch(c,s,2411,EventType::EVENT_ENTER_STAGE,WatcherScope::TEAM,0,
                [s,m](BattleContext* b,const BattleEvent& e){
                    if(e.actor!=1-s)return false;
                    g_core->apply_anomaly(b,1-s,m==1?7:6,random_anomaly_duration(),s);
                    return true;
                });
        }
    }
    return EffectResult::kOk;
}
template<int Id>
EffectResult defer(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    std::vector<int> payload{s,c->roundCount,Id};
    if constexpr(Id==2414)payload.insert(payload.end(),a.int_args+2,a.int_args+4);
    auto st=acting_side_is_first(c)?State::BATTLE_FIRST_AFTER_ACTION:State::BATTLE_SECOND_AFTER_ACTION;
    Effect e(Id,0,s,1,EffectArgs(payload),after);
    auto ce=std::make_unique<ContinuousEffect>(e,st,s,1,c->roundCount);
    ce->source_id_=Id;
    c->register_skill_effect(st,s,std::move(ce));
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2408,protect)
SKILL_EFFECT(2409,control)
EffectResult reopen2411(BattleContext* c,const EffectArgs& a){return defer<2411>(c,a);}
SKILL_EFFECT(2411,reopen2411)
SKILL_EFFECT(2413,restore)
EffectResult heal2414(BattleContext* c,const EffectArgs& a){return defer<2414>(c,a);}
SKILL_EFFECT(2414,heal2414)
CARRY_EFFECT(2415,lotus)
CARRY_EFFECT(2416,lotus)
