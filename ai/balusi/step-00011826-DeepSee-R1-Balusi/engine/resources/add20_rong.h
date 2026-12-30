#pragma once
// effect_icon 2552、effect_des 577/578。随本体保存主副位，次数按实际使用攻击扣除。
#include <fsm/battleContext.h>
namespace rong20 {
enum Key { role=255200, entries, giftEnd, total, typeLeft, ignoreLeft, ignorePct, verdict, chain, execution, attackStamp, lastLoss, beforeReduction, vacant, reserveHp, reservePP };
inline int get(ElfPet& p,int k){
    auto it=p.soulmark_storage.find(k);
    if(it==p.soulmark_storage.end())return 0;
    const auto* n=std::any_cast<int>(&it->second);
    return n?*n:0;
}
inline bool axe(ElfPet& p){return get(p,role)==1;}
// 官方词条 579–581。副位从未上场时有独立的满体力和满 PP。
// 只保存五槽数值，技能本身及可用性规则仍由团体共用。
inline bool paired(ElfPet& p){return p.soulMark.id==2552 && !get(p,vacant);}
inline void exchange(ElfPet& p,bool takeover){
    int hp=p.soulmark_storage.contains(reserveHp)?get(p,reserveHp):p.numericalBase[NumericalPropertyIndex::HP];
    p.soulmark_storage[reserveHp]=p.hp;
    p.hp=std::min(hp,p.numericalBase[NumericalPropertyIndex::HP]);
    for(int i=0;i<5;++i){
        auto& skill=p.skills[i];
        int key=reservePP+i;
        int next=p.soulmark_storage.contains(key)?get(p,key):skill.maxPP;
        p.soulmark_storage[key]=skill.pp;
        skill.pp=next;
    }
    p.soulmark_storage[role]=axe(p)?2:1;
    if(takeover){
        p.soulmark_storage[vacant]=1;
        p.on_stage_storage.erase(total);
    }
}
inline bool marked(ElfPet& p){return any_int_or(p.on_stage_storage[verdict])||get(p,chain);}
inline void apply_order(BattleContext* c,int s){
    auto& p=c->getPet(s);
    if(get(p,typeLeft)<=0)return;
    auto& w=c->ws;
    const int alt[2]={axe(p)?16:11,axe(p)?11:20};
    const auto def=w.view_elementalAttributes[1-s];
    w.restraint_view[s]=std::max(g_core->restraint_multiplier(alt,def),
                                  g_core->restraint_multiplier(w.skill_element_view[s],def));
}
}
