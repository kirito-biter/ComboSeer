#pragma once
// effect_icon 2511 / effect_des 519–522. Both plugins use scalar per-pet counters.
namespace add11 {
inline int& counter(std::map<int,std::any>& storage,int key){
    auto& a=storage[key];
    if(!a.has_value()) a=0;
    return std::any_cast<int&>(a);
}
inline int& layer(ElfPet& p,int id){return counter(p.soulmark_storage,id);}
inline int& local(ElfPet& p,int id){return counter(p.on_stage_storage,id);}
inline bool landed(ApplyAnomalyResult r){
    return r==ApplyAnomalyResult::SUCCESS || r==ApplyAnomalyResult::REPLACED_EXISTING
        || r==ApplyAnomalyResult::DURATION_EXTENDED;
}
inline bool used(BattleContext* c,int s){return c->skill_use_seq[s]>c->ws.skill_use_seq_round_start[s];}
inline bool attack(BattleContext* c,int s){
    return c->roundChoice[s][0]==1 && c->getPet(s).skills.at(c->roundChoice[s][1]).type!=SkillType::Attribute;
}
inline int cap(ElfPet& p){return p.numericalBase[NumericalPropertyIndex::HP];}
constexpr int thunder=2511519,fire=2511520,core=2215253;
}
