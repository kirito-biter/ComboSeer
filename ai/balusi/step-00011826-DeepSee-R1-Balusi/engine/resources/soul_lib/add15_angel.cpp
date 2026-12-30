// effect_icon 1940，effect_des 439/440。提前触发和阶段末共用每轮限次。scenario_11500。
#include "common.h"
namespace {
bool raised(BattleContext* c,int s){
    for(int i=0;i<6;i++)if(c->ability_level(s,i)>0)return true;
    return false;
}
void take(ShieldBank& from,ShieldBank& to){
    int n=from.total();
    if(!n)return;
    from.clear();
    int old=to.quantity_of(1940);
    if(old)to.refresh_source(1940,n+old);
    else to.add(ShieldBank::kSoulShieldPriority,n,1940,0);
}
void moment(BattleContext* c,int s,bool mercy){
    auto& p=c->getPet(s);
    int f=1-s,h=resolve_pet_max_hp(p);
    auto& last=p.on_stage_storage[mercy?1940440:1940439];
    if(p.hp<=0||any_int_or(last,-1)==c->roundCount)return;
    if(mercy){
        if(p.hp*2>=h)return;
        last=c->roundCount;
        bool ill=false;
        for(int i=0;i<=kOfficialAbnormalStatusMaxId;i++)if(g_core->has_active_anomaly(c,s,i)){ill=true;break;}
        g_core->heal_amount(c,s,h*(ill?2:1)/3);
        const int ids[]={6,7};
        if(ill)g_core->cure_anomalies(c,s,ids,2);
    }else{
        if(raised(c,s))return;
        last=c->roundCount;
        auto& q=c->getPet(f);
        take(q.shield_bank_,p.shield_bank_);
        take(q.hood_bank_,p.hood_bank_);
        if(!raised(c,f))return;
        auto r=g_core->stat_drop(c,f,2,2,s);
        g_core->stat_drop(c,f,3,2,s);
        if(r==StatDropResult::IMMUNE&&g_core->clear_stat_boosts_as(c,f,s)>0){
            p.on_stage_storage[1940001]=c->roundCount+(c->currentState==State::BATTLE_ROUND_END);
            c->ws.battle_attrs[f][NumericalPropertyIndex::PHYSICAL_ATTACK]=0;
            c->ws.battle_attrs[f][NumericalPropertyIndex::SPECIAL_ATTACK]=0;
        }
    }
}
EffectResult entry(BattleContext* c,const SoulNodeArgs& a){
    if(c->on_stage[a.owner]!=a.host_slot||c->getPet(a.owner).soulMark.id!=1940)
        return EffectResult::kOk;
    int s=a.owner;
    for(auto type:{EventType::EVENT_SKILL_USED,EventType::EVENT_HIT}){
        c->event_center_.register_watcher(type,s,c->roundCount,0,false,
            [s,type](BattleContext* b,const BattleEvent& e){
                if(e.actor!=1-s||b->getPet(s).soulMark.id!=1940)return;
                bool hit=type==EventType::EVENT_HIT;
                if(hit?b->ws.skill_type_view[e.actor]!=int(SkillType::Attribute):!e.used_attribute)
                    moment(b,s,hit);
            },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1940,BattleCallbackCopy::Audited);
    }
    return EffectResult::kOk;
}
EffectResult dodge(BattleContext* c,const SoulNodeArgs& a){
    if(c->on_stage[a.owner]!=a.host_slot||c->getPet(a.owner).soulMark.id!=1940)
        return EffectResult::kOk;
    auto& p=c->getPet(a.owner);
    const auto& db=p.soulMark.args.owned_int_args;
    if(db.size()<3)throw std::logic_error("1940 missing args, host="+std::to_string(p.id));
    int i=c->executing_skill_slot(a.opp);
    if(i>=0&&i<5&&c->getPet(a.opp).skills[i].type!=SkillType::Attribute)
        c->ws.dodge_rate[a.owner]=raised(c,a.owner)?0.f:db[0]/100.f;
    if(c->currentState==State::BATTLE_FIRST_MOVE_RIGHT){
        if(p.hp*db[1]<resolve_pet_max_hp(p))c->ws.preemptive_level[a.owner]+=db[2];
        if(any_int_or(p.on_stage_storage[1940001],-1)==c->roundCount){
            c->ws.battle_attrs[a.opp][NumericalPropertyIndex::PHYSICAL_ATTACK]=0;
            c->ws.battle_attrs[a.opp][NumericalPropertyIndex::SPECIAL_ATTACK]=0;
        }
    }
    return EffectResult::kOk;
}
EffectResult endPhase(BattleContext* c,const SoulNodeArgs& a){
    if(c->on_stage[a.owner]!=a.host_slot||c->getPet(a.owner).soulMark.id!=1940)
        return EffectResult::kOk;
    moment(c,a.owner,false);moment(c,a.owner,true);
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(1940,{
    SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&entry,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_FIRST_MOVE_RIGHT,&dodge,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_FIRST_AFTER_ACTION,&dodge,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_ROUND_END,&endPhase,false,false,SoulScope::STAGE,true)
});
