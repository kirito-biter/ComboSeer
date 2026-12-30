#pragma once
#include <effects/future_link.h>
// effect_des 244/245/247。链接只参与档位，不扣链接来抵消崩溃。
namespace orders16 {
constexpr int orders=2198000,broken=2198001,forced=2198002,final_order=2198003;
constexpr int carry=2198010,selected=2198020;
// 术语二 L169–170、星皇篇 L42。只重置由崩溃锁住的招，普通阵亡保留原状。
// 留下零指令的记录，避免复活再入场时按首次登场发放三道指令。
inline void reset_after_wrath(ElfPet& p){
    auto& v=p.soulmark_storage;
    if(!v.contains(broken)||any_int_or(v.at(broken))<=0)return;
    for(int i=0;i<5;++i)
        if(v.erase(broken+100+i))p.skills[i].is_locked=false;
    v.erase(broken);
    v.erase(2112);
    v.erase(2113);
    v[orders]=0;
}
inline int grade(BattleContext* c,int s){
    return any_int_or(c->getPet(s).soulmark_storage[orders])+future_link_level(c,s,c->on_stage[s]);
}
inline void refreshPP(BattleContext* c,int s){
    auto& p=c->getPet(s);
    bool free=grade(c,s)>0;
    for(auto& sk:p.skills)sk.register_usability_effect(2198,SkillUsabilityEffectType::IgnorePP,free);
}
inline void update(BattleContext* c,int s){
    refreshPP(c,s);
    if(c->getPet(s).soulmark_storage.contains(2112)){
        uint64_t mask=0;
        for(int i=0;i<kOfficialAbnormalStatusSlotCount;++i)
            if(i!=int(AbnormalStatusId::ParasitizeOpponent)&&abnormal_status_kind(i)==AbnormalStatusKind::Control)mask|=1ULL<<i;
        c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),mask,0,0,true,EffectScope::ON_STAGE,0,2112);
    }
}
inline void collapse(BattleContext* c,int s,int slot,int effect){
    auto& p=c->getPet(s);
    auto& v=p.soulmark_storage;
    if(effect==2115){
        slot=0;
        while(slot<5&&(p.skills[slot].id<=0||v.contains(broken+100+slot)||
              std::any_of(p.skills[slot].rawEffectRecords.begin(),p.skills[slot].rawEffectRecords.end(),
                          [](auto& r){return r.effect_id==2115;})))++slot;
        if(slot==5){
            if(c->getPet(1-s).hp>0){v[final_order]=true;c->declare_extra_action(s);}
            return;
        }
        effect=0;
        for(auto& r:p.skills[slot].rawEffectRecords)if(r.effect_id>=2111&&r.effect_id<=2114)effect=r.effect_id;
    }
    int n=any_int_or(v[orders]);
    if(n>0)v[orders]=n-1;
    else {
        p.skills[slot].is_locked=true;
        v[broken+100+slot]=true;
        v[broken]=any_int_or(v[broken])+1;
        if(effect==2111){
            // 绑在受术者，换下即失效，非回合类。
            c->rule_center_.grant_seal(1-s,c->on_stage[1-s],2111,1-s,SealKind::SEAL_ATTRIBUTE,
                std::numeric_limits<int>::max(),0,false,EffectScope::ON_STAGE);
        } else if(effect==2112||effect==2113)v[effect]=true;
        else if(effect==2114)v[orders]=std::min(3,n+2);
    }
    update(c,s);
}
}
