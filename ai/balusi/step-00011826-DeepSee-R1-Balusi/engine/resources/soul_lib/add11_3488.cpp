// 1083. Fixed drains restore only actual HP lost. 2545 form keys come from the carry scan.
#include "common.h"
#include "../absorb.h"
#include "../add11_shared.h"
namespace {
using namespace add11;
EffectResult enter(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    auto& p=c->getPet(s);
    int form=layer(p,2545);
        if(form==25803){
            bool full=true;
            for(auto& k:p.skills)if(k.pp<k.maxPP)full=false;
            if(full){
                for(auto& ally:c->seerRobot[s].elfPets)if(ally.hp>0){
                    if(&ally==&p)g_core->heal_amount(c,s,100);
                    else ally.hp=std::min(cap(ally),ally.hp+100);
                }
            }else g_core->pp_restore(c,s,1,false);
        }else if(form==25415)c->grant_skill_invalid(s,t,c->on_stage[s],2545,SealKind::SEAL_ATTRIBUTE_HIT,0,1,false);
    return EffectResult::kOk;
}
EffectResult ghost(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    auto& p=c->getPet(s);auto& q=c->getPet(t);
    int form=layer(p,2545);
    switch(c->currentState){

    case State::BATTLE_FIRST_MOVE_RIGHT:
        if(form && c->roundChoice[s][0]==1 && p.skills.at(c->roundChoice[s][1]).id==form)
            ++c->ws.preemptive_level[s];
        break;
    case State::BATTLE_FIRST_BEFORE_SKILL_HIT:
    case State::BATTLE_SECOND_BEFORE_SKILL_HIT:
        if(c->roundChoice[s][0]==1 && p.hp>0 && q.hp>0){
            absorb_hp::take(c,s,t,layer(p,1083)?250:150,DamageKind::FIXED);
            if(q.hp==0)local(p,1083002)=c->roundCount+1;
            layer(p,1083)=1;
        }
        break;
    case State::BATTLE_OPPONENT_DEFEAT_STATUS:
        if(used(c,s)){
            local(p,1083001)=1;
            if(q.hp<=0)layer(p,1083)=0;
        }
        if(!q.hp && local(p,1083001) && (find_defeated_foe_slot(c,s)>=0 || local(p,1083002)==c->roundCount+1)){
            std::array<int,6> buffs{};
            for(int i=0;i<6;++i)buffs[i]=std::max(0,c->ability_levels[t][i]);
            bool stolen=g_core->transfer_stat_boosts(c,t,s)>0;
            c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,1,false,
                [s,t,stolen,buffs,slot=c->on_stage[t]](BattleContext* b,const BattleEvent& ev){
                    // 1083 只影响直接接替被击败者的精灵，连续补位不能重复结算。
                    if(ev.actor!=t || b->prev_on_stage_slot[t]!=slot)return;
                    if(!stolen)g_core->apply_anomaly(b,t,6,random_anomaly_duration(),s);
                    else for(int i=0;i<6;++i)if(buffs[i])g_core->stat_drop(b,t,i,buffs[i],s);
                },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1083);
        }
        break;
    default:break;
    }
    return EffectResult::kOk;
}
#define GHOST(st) SoulMarkNodeRef(State::st,ghost,false,false,SoulScope::STAGE,true)
SOUL_PROGRAM(1083,{SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,enter,false,false,SoulScope::STAGE,true),GHOST(BATTLE_FIRST_MOVE_RIGHT),
    GHOST(BATTLE_FIRST_BEFORE_SKILL_HIT),GHOST(BATTLE_SECOND_BEFORE_SKILL_HIT),GHOST(BATTLE_OPPONENT_DEFEAT_STATUS)});
}
