// effect_info 1270,2389,2545 and DES 544/545. Carry dispatch is independent of hitting.
#include "common.h"
#include "../add11_shared.h"
namespace {
using namespace add11;
EffectResult fear(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    if(!landed(g_core->apply_anomaly_checked(c,t,a.int_args[3],random_anomaly_duration(),s,a.int_args[2],ChanceSource::Skill)))
        c->grant_skill_invalid(s,t,c->on_stage[s],1270,SealKind::SEAL_ALL,a.int_args[4],0,false);
    return EffectResult::kOk;
}
EffectResult mystic(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    for(int i=0;i<6;++i)if(c->ability_levels[s][i]>0)c->ws.no_weakness[s]=true;
    return EffectResult::kOk;
}
void carry(BattleContext* c,int s,int,int){
    for(auto& p:c->seerRobot[s].elfPets){
        bool has=false,flower=false,armor=false;
        for(auto& k:p.skills){
            for(auto& e:k.rawEffectRecords)has|=e.effect_id==2545;
            flower|=k.id==25803;
            armor|=k.id==25415;
        }
        if(has&&flower!=armor){
            layer(p,2545)=flower?25803:25415;
            p.elementalAttributes[0]=flower?19:14;
            p.elementalAttributes[1]=0;
        }
    }
}
SKILL_EFFECT(1270,fear);
SKILL_EFFECT(2389,mystic);
CARRY_EFFECT(2545,carry);
}
