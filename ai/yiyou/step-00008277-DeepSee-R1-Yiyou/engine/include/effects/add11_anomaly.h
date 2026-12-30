#pragma once
#include <fsm/battleContext.h>

// DES 519/520 change what an anomaly does before changing its displayed identity.
// Leave queries for counts, immunities, curing and status duration untouched.
namespace add11 {
inline bool active_layer(const BattleContext* c,int side,int key){
    int slot=c->on_stage[side];
    if(slot<0||slot>=6)return false;
    const auto& p=c->seerRobot[side].elfPets[slot];
    auto value=[](const auto& map,int id){
        auto it=map.find(id);
        if(it==map.end())return 0;
        auto n=std::any_cast<int>(&it->second);
        return n?*n:0;
    };
    return value(p.soulmark_storage,key)>0 || value(p.on_stage_storage,2511521)>c->roundCount;
}
inline bool anomaly_effect(const BattleContext* c,int side,int id){
    const bool active=c->has_active_abnormal_status(side,id);
    if(side<0||side>1)return false;
    const int bolt=static_cast<int>(AbnormalStatusId::ThunderRelease);
    const int burn=static_cast<int>(AbnormalStatusId::Burn);
    if(!active && id!=bolt && id!=burn)return false;
    auto weak=[](int i){return abnormal_status_kind(i)==AbnormalStatusKind::Debuff;};
    auto extra=[](int i){return is_effect_subsidiary_abnormal_status(static_cast<AbnormalStatusId>(i));};
    if(active){
        if(weak(id)&&active_layer(c,side,2511519))return false;
        if(extra(id)&&active_layer(c,1-side,2511520))return false;
        return true;
    }
    if(!active_layer(c,id==bolt?side:1-side,id==bolt?2511519:2511520))return false;
    for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i)
        if((id==bolt?weak(i):extra(i))&&c->has_active_abnormal_status(side,i))return true;
    return false;
}
}
