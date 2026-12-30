// 2215 and DES 253,254. The temporary HP cap belongs to the recipient's slot.
#include "common.h"
#include "../add11_shared.h"
namespace {
using namespace add11;
EffectResult blessing(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],slot=a.int_args[1];
    auto& left=layer(c->seerRobot[s].elfPets[slot],2215254);
    if(c->on_stage[s]==slot&&left>0){
        if(c->currentState==State::BATTLE_ROUND_START)
            c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,1,2215,false,EffectScope::ON_STAGE,0,2215);
        else if(!--left)g_core->reduce_max_hp_flat(c,s,slot,500,1);
    }
    return EffectResult::kOk;
}
void inherit(BattleContext* c,int s,int n){
    int slot=c->on_stage[s];
    auto& p=c->getPet(s);
    p.shield_bank_.add(ShieldBank::kSoulShieldPriority,500,2215,0);
    p.hood_bank_.add(ShieldBank::kSoulShieldPriority,500,2215,0);
    g_core->raise_max_hp_flat(c,s,slot,500);
    layer(p,2215254)=n;
    for(auto st:{State::BATTLE_ROUND_START,State::BATTLE_OLD_ROUND_END_2}){
        Effect effect(2215,0,s,-1,EffectArgs(std::vector<int>{s,slot}),blessing);
        auto tick=std::make_unique<ContinuousEffect>(effect,st,s,-1,c->roundCount);
        tick->scope_=EffectScope::TEAM;
        tick->source_id_=2215254+slot;
        c->register_skill_effect(st,s,std::move(tick));
    }
}
EffectResult enter(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    auto& p=c->getPet(s);
    {
        c->register_damage_effect(DamagePhase::CAP,s,DamageEffectCategory::MITIGATE,[](BattleContext* b,int side){
            auto& d=b->resolvedDamage;
            if(d.defenderId==side && d.isRed && local(b->getPet(side),2215) &&
               !b->ws.attack_credential[1-side].ignore_damage_limit)
                d.final=std::min(d.final,cap(b->getPet(side))/3);
        });
        c->register_pink_damage_effect(PinkDamagePhase::AMP,s,[](BattleContext* b,int side){
            auto& d=b->resolvedPink;
            if(d.actor==side&&d.target!=side)d.final=d.final*(100+10*layer(b->getPet(side),core))/100;
        });
    }
    return EffectResult::kOk;
}
EffectResult jasmine(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    auto& p=c->getPet(s);
    if(c->currentState==State::BATTLE_AFTER_DEFEATED){
        if(p.hp<=0)c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,1,false,
            [s,n=1+layer(p,core),slot=c->on_stage[s]](BattleContext* b,const BattleEvent& e){
                if(e.actor==s && b->prev_on_stage_slot[s]==slot)inherit(b,s,n);
            },WatcherScope::TEAM,0,2215);
    }else{
        local(p,2215)=attack(c,t);
        if(local(p,2215)){
            // 茉蕊儿：从仍有 PP 的技能中等概率抽取，空槽不消耗本次清零。
            std::vector<ChanceOption> slots;
            for(int i=0;i<5;++i)
                if(c->getPet(t).skills[i].pp>0)slots.push_back({i,1});
            if(!slots.empty())g_core->pp_zero_slot(c,t,choose_soul_slot(*c,2215,0,s,t,slots),s);
        }
        else if(c->roundChoice[t][0]==1){
            for(auto type:{ImmunityType::ANOMALY,ImmunityType::STAT_DROP})
                c->grant_immunity(s,type,coverage_all(),0,1,2215000+int(type),false,EffectScope::ON_STAGE,0,2215);
        }else layer(p,core)=std::min(3,layer(p,core)+1);
    }
    return EffectResult::kOk;
}
SOUL_PROGRAM(2215,{SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,enter),
    SoulMarkNodeRef(State::BATTLE_ROUND_START,jasmine),SoulMarkNodeRef(State::BATTLE_AFTER_DEFEATED,jasmine)});
}
STATE_DISPLAY(2215253,"灵茉之芯","int")
STATE_DISPLAY(2215254,"芳馨之祝剩余回合","int")
