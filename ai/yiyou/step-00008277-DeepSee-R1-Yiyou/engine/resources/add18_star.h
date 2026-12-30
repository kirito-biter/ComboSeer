#pragma once
#include <effects/future_link.h>
// effect_des 185,370. 跨插件只存整数，解析以对方宠位与技能槽绑定。
namespace {
namespace star18 {
constexpr int layers=4450180, parsed=4450181, first=4450182, speed=4450183, hp=4450184, snapshot=4450185;
inline int read(ElfPet& p,int k){
    auto it=p.soulmark_storage.find(k);
    return it==p.soulmark_storage.end()?0:any_int_or(it->second);
}
// 244：链接只参与档位，不计入 185 的实体存量、不消耗链接来免异常。
inline int grade(BattleContext* c,int s){
    return std::min(3,read(c->getPet(s),layers)+future_link_level(c,s,c->on_stage[s]));
}
inline void shield(BattleContext* c,int s,int n){
    n=std::min(n,3);
    c->getPet(s).soulmark_storage[layers]=n;
    if(n)c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,0,2041,false,EffectScope::ON_STAGE,n,2041);
}
inline int current(BattleContext* c,int s){
    int code=read(c->getPet(s),parsed)-1;
    return code>=0 && code/5==c->on_stage[1-s]?code%5:-1;
}
inline Skills* release(BattleContext* c,int s,ElfPet& host){
    int code=read(host,parsed)-1;
    if(code<0)return nullptr;
    auto& sk=c->seerRobot[1-s].elfPets[code/5].skills[code%5];
    sk.is_locked=false;
    host.soulmark_storage.erase(parsed);
    return &sk;
}
inline bool analyze(BattleContext* c,int s,int i){
    if(i<0||i>=5||current(c,s)>=0)return false;
    auto& host=c->getPet(s);
    auto& sk=c->getPet(1-s).skills[i];
    if(sk.is_locked)return false;
    release(c,s,host);
    host.soulmark_storage[parsed]=int(1+c->on_stage[1-s]*5+i);
    sk.is_locked=true;
    return true;
}
}
}
