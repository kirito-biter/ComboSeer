#pragma once
#include <fsm/battleContext.h>
namespace light04 {
constexpr int layers=3311040, divine=3311041, revived=3311042, boostUntil=3311043, received=3311044, unlocked=3311045;
inline int read(ElfPet& p,int key){
    auto it=p.soulmark_storage.find(key);
    if(it!=p.soulmark_storage.end())if(auto n=std::any_cast<int>(&it->second))return *n;
    return 0;
}
// 2468「每获得」累计解锁；597 只衰减当前层。190450_02 T17–25 退系后仍有七技。
inline void gain(ElfPet& p,int n){
    for(int key:{layers,unlocked})p.soulmark_storage[key]=std::min(7,read(p,key)+n);
}
inline bool has(const Skills& sk,int id){
    for(auto& r:sk.rawEffectRecords)if(r.effect_id==id)return true;
    return false;
}
inline bool selected(BattleContext* c,int s,int id){
    int i=c->roundChoice[s][1];
    return c->roundChoice[s][0]==1 && i>=0 && i<5 && has(c->getPet(s).skills[i],id);
}
}
