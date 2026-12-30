// 1364 以实际附加的控制为准，抽样不放回。1807 选择期判自身弱化。
#include "common.h"
#include "../add08_common.h"
namespace {
EffectResult decay(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    std::array<int,6> pool{2,5,1,22,15,27};
    bool controlled=false;
    for(int i=0;i<2;++i){
        int j=choose_skill_range(*ctx,1364,i,s,t,i,5);
        std::swap(pool[i],pool[j]);
        int id=pool[i];
        auto r=g_core->apply_anomaly_checked(ctx,t,id,random_anomaly_duration(),s,100,ChanceSource::Skill);
        if((id==22||id==15||id==27)&&add08::landed(r))controlled=true;
    }
    if(!controlled)g_core->seal_skill(ctx,s,t,1364,true,false,0,2,true,-1,EffectScope::ON_STAGE,false,100,false);
    return EffectResult::kOk;
}
EffectResult haste(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    if(add08::stat(ctx,s,-1))ctx->ws.preemptive_level[s]+=2;
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1364,decay);
SKILL_EFFECT(1807,haste);
