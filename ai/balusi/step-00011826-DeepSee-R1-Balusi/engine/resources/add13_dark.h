#pragma once
// effect_des 116 / 260 / 261. 计数随目标而非队伍，直接供 fullstate 展示。
namespace dark13 {
constexpr int seed=116, cause=260, root=261;
inline int count(const ElfPet& p,int id){
    for(auto& m:p.marks)if(m.id==id)return m.count;
    return 0;
}
inline void harvest(ElfPet& p){
    add_mark(p.marks,root,"秽黯之根",std::min(5,count(p,root)+1));
}
inline void healPenalty(BattleContext* c,int t,bool active){
    auto& bag=c->getPet(t).on_stage_storage;
    constexpr int key=2220260;
    if(active&&!bag.count(key)){c->heal_mod_pct[t]-=25;bag[key]=1;}
    if(!active&&bag.erase(key))c->heal_mod_pct[t]+=25;
}
}
