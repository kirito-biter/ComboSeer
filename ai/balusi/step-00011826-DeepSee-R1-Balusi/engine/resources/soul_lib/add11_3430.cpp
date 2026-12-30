// 1029. Snapshot threshold at round start. Immunity follows actual use.
#include "common.h"
#include "../add11_shared.h"
namespace {
using namespace add11;
EffectResult star(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    auto& p=c->getPet(s);
    if(c->currentState==State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END){
        local(p,2562)=c->has_any_active_abnormal_status(s)?0:c->roundCount+2;
    }else if(c->currentState==State::BATTLE_ROUND_START){
        local(p,1029001)=100LL*p.hp<30LL*cap(p);
        if(c->has_any_active_abnormal_status(s))
            for(auto& slot:c->ws.damage_reduce_add[s])if(!slot){slot=p.hp<c->getPet(t).hp?80:30;break;}
        if(local(p,1029002)==c->roundCount && attack(c,t) &&
            int(c->getPet(t).skills.at(c->roundChoice[t][1]).type)==local(p,1029003))
            c->rule_center_.grant_seal(s,c->on_stage[s],1029,t,SealKind::SEAL_ATTACK,0,1,false,
                                        EffectScope::ON_STAGE,nullptr,0,false,c->roundCount);
    }else if(used(c,s)){
        local(p,1029002)=c->roundCount+1;
        local(p,1029003)=c->ws.skill_type_view[s]==int(SkillType::Attribute)?int(SkillType::Special):int(SkillType::Physical);
        if(local(p,1029001)){
            g_core->force_hp_to_zero(c,t,s);
            for(int i=0;i<5;++i)g_core->pp_zero_slot(c,s,i,s);
            g_core->break_round_effects(c,s);
        }
    }
    return EffectResult::kOk;
}
#define STAR(st) SoulMarkNodeRef(State::st,star,false,false,SoulScope::STAGE,true)
SOUL_PROGRAM(1029,{STAR(BATTLE_ROUND_START),STAR(BATTLE_FIRST_AFTER_ACTION),
    STAR(BATTLE_SECOND_AFTER_ACTION),STAR(BATTLE_ROUND_REDUCTION_NEW_ROUND_END)});
}
