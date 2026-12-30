#pragma once
#include <fsm/battleContext.h>
#include "gaia_wudao_runtime.h"
// effect_des 596。跨插件只共享剩余项数，取出顺序固定，不能任意挑选。
namespace vessel66 {
constexpr int key=2567600;
inline int remaining(const BattleContext* c,int s){
    const auto& data=c->seerRobot[s].elfPets[c->on_stage[s]].soulmark_storage;
    auto i=data.find(key);
    if(i!=data.end())if(auto n=std::any_cast<int>(&i->second))return *n;
    return 0;
}
inline bool divine(const BattleContext* c,int s){
    return c->seerRobot[s].elfPets[c->on_stage[s]].elementalAttributes[0]==223;
}
inline void transform(BattleContext* c,int s){
    auto& p=c->getPet(s);
    if(divine(c,s)||p.soulMark.id!=2567)return;
    p.elementalAttributes={223,0};
    c->ws.view_elementalAttributes[s][0]=223;c->ws.view_elementalAttributes[s][1]=0;
    int n=std::max(0,remaining(c,s)-1);
    p.soulmark_storage[key]=n;
    int mask=(n<4?kPierceFixed:0)|(n<3?kPiercePercent:0)|(n<2?kPierceStatDrop:0)|(n<1?kPierceAnomaly:0);
    c->rule_center_.grant_attach_pierce(s,2567,mask,[s,h=c->on_stage[s]](BattleContext* w,int,int,bool){
        return w->on_stage[s]!=h && w->seerRobot[s].elfPets[h].hp>0 && !w->block_offstage_to_onstage
            && !gaia_bench_target_locked(w,1-s);
    });
    for(auto& record:p.skills[4].rawEffectRecords)
        if(record.effect_id==2605)p.skills[4].register_usability_effect(2605,SkillUsabilityEffectType::IgnorePP);
}
}
