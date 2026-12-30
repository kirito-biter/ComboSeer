#pragma once
#include <primitives/battle_primitives.h>
#include "absorb.h"
namespace add05 {
constexpr auto ok=EffectResult::kOk;
using Arg=const EffectArgs&;
using C=BattleContext*;
inline int& val(ElfPet& pet,int id,bool stage=false){
    auto& v=(stage?pet.on_stage_storage:pet.soulmark_storage)[id];
    if(!std::any_cast<int>(&v))v=0;
    return *std::any_cast<int>(&v);
}
inline int& value(C c,int s,int id,bool stage=false){return val(c->getPet(s),id,stage);}
inline int maximum(C c,int s){return c->getPet(s).numericalBase[NumericalPropertyIndex::HP];}
inline bool up(C c,int s){return std::ranges::any_of(c->ability_levels[s],[](int v){return v>0;});}
inline bool used(C c,int s){return c->skill_use_seq[s]>c->ws.skill_use_seq_round_start[s];}
inline const Skills* selected(C c,int s){
    int i=c->roundChoice[s][1];
    if(c->roundChoice[s][0]!=1||i<0||i>=int(c->getPet(s).skills.size()))return nullptr;
    return &c->getPet(s).skills[i];
}
inline bool attack(C c,int s){auto p=selected(c,s);return p&&p->type!=SkillType::Attribute;}
inline int absorb(C c,int s,int n,DamageKind kind=DamageKind::FIXED){
    return absorb_hp::take(c,s,1-s,n,kind).lost;
}
inline void immune(C c,int s,ImmunityType type,int id,int rounds=1,uint64_t mask=0){
    c->grant_immunity(s,type,coverage_all(),mask,rounds,id,true,EffectScope::ON_STAGE,0,id);
}
inline void random_two(C c,int s,int id){
    int slots[5],n=0;
    for(int i=0;i<5;i++)if(c->getPet(1-s).skills[i].pp>0)slots[n++]=i;
    for(int i=0;i<2&&n;i++){
        int k=g_core->choose_legacy_range(c,0,n-1,chance_site(ChanceSiteKind::NativeSkill,id,i,s,1-s),ChanceSingleton::ConsumeDraw);
        g_core->pp_zero_slot(c,1-s,slots[k],s);
        slots[k]=slots[--n];
    }
}
constexpr int form=214800,ready=214801,holy=214802,dark=214803,previous=214804,stamp=214805;
inline void change(C c,int s,int evil){
    value(c,s,form)=evil;
    value(c,s,ready,true)=1;
    c->revoke_immunity(s,form);
    immune(c,s,evil?ImmunityType::STAT_DROP:ImmunityType::ANOMALY,form,0);
}
inline void layer(C c,int s,int evil){
    auto& n=value(c,1-s,evil?dark:holy);
    n=std::min(3,n+1);
}
inline void annihilate(C c,int s,int limit){
    int t=1-s;
    auto& h=value(c,t,holy);auto& d=value(c,t,dark);
    while(h&&d&&limit-->0&&c->getPet(t).hp>0){
        --h;--d;
        c->suppress_extra_action(t);
        immune(c,t,ImmunityType::HEAL_BLOCK,214806);
        g_core->deal_true_damage(c,t,238,s);
    }
}
}
