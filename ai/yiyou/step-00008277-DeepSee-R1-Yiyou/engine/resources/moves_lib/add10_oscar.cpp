// effect_info 2125、2556，effect_des 561–563。携带在建队时生效。
#include "common.h"
namespace {
EffectResult guard(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],slot=a.int_args[1];
    auto& host=c->seerRobot[s].elfPets[slot];
    auto& mem=host.soulmark_storage;
    if(c->currentState==State::BATTLE_FIRST_MOVE_RIGHT){
        if(c->getPet(s).id==3425 && any_int_or(mem[255601])==c->roundCount)
            c->ws.preemptive_level[s]+=any_int_or(mem[255602]);
        return EffectResult::kOk;
    }
    constexpr int pairs[][2]={{2,22},{5,15},{10,0}};
    bool present=c->getPet(s).id==3425;
    int spent=present?0:any_int_or(mem[255603]), bonus=0;
    for(int i=0;i<3;++i){
        if(!(spent&(1<<i)) && g_core->cure_anomalies(c,s,pairs[i],2)){
            if(present) ++bonus;
            else spent|=1<<i;
        }
    }
    mem[255603]=spent;
    mem[255601]=c->roundCount+1;
    mem[255602]=bonus;
    return EffectResult::kOk;
}
void carry(BattleContext* c,int s,int i,int id){
    for(int slot=0;slot<6;++slot){
        auto& p=c->seerRobot[s].elfPets[slot];
        if(p.id!=3425 || p.skills[i].id!=(id==2125?37198:38525))continue;
        if(id==2125){p.soulmark_storage[212500]=true;continue;}
        c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
            [s,slot](BattleContext* b,const BattleEvent& e){
                if(e.actor==s && b->getPet(s).id==3425)b->seerRobot[s].elfPets[slot].soulmark_storage.erase(255603);
            },WatcherScope::TEAM,0,id);
        for(State st:{State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END,State::BATTLE_FIRST_MOVE_RIGHT}){
            Effect e(id,0,s,-1,EffectArgs(std::vector<int>{s,slot}),guard);
            auto ce=std::make_unique<ContinuousEffect>(e,st,s,-1,c->roundCount);
            ce->source_id_=id;
            ce->scope_=EffectScope::TEAM;
            c->register_skill_effect(st,s,std::move(ce));
        }
        break;
    }
}
}
CARRY_EFFECT(2125,carry)
CARRY_EFFECT(2556,carry)
