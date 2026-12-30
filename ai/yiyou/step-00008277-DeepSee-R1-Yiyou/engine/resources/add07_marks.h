#pragma once
// effect_des 391–398. Pet-owned marks survive switching. One count per move slot.
#include <fsm/battleContext.h>
namespace fatal07 {
inline int cracks(const ElfPet& p){
    for(auto& m:p.marks)if(m.id==391)return m.count;
    return 0;
}
inline std::string label(int slot){return "致命印记"+std::to_string(slot+1);}
inline int count(const ElfPet& p,int slot){
    for(auto& m:p.marks)if(m.id==392 && m.name==label(slot))return m.count;
    return 0;
}
template<class Pick> void scatter(BattleContext* c,int t,int n,bool roster,Pick pick){
    for(int i=0;i<n;++i){
        std::vector<int> choices;
        for(int j=0;j<6;++j){
            if(!roster && j!=c->on_stage[t])continue;
            auto& p=c->seerRobot[t].elfPets[j];
            if(p.hp<=0 || p.is_locked)continue;
            int total=0;
            for(auto& m:p.marks)if(m.id==392)total+=m.count;
            if(total>=5)continue;
            for(int k=0;k<5;++k)if(p.skills[k].id>0 && count(p,k)<3)choices.push_back(5*j+k);
        }
        if(choices.empty())return;
        int choice=choices[pick(int(choices.size())-1)];
        auto& p=c->seerRobot[t].elfPets[choice/5];
        auto name=label(choice%5);
        auto it=std::find_if(p.marks.begin(),p.marks.end(),[&](auto& m){return m.id==392 && m.name==name;});
        if(it==p.marks.end())p.marks.emplace_back(392,name,1);
        else ++it->count;
    }
}
}
