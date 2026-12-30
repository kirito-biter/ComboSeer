#pragma once
#include "add05_rules.h"
namespace add05 {
constexpr int seal=205700,seen=205701,swap=205702,snapshot=205703,throne=205704,
              crowned=205705,decree=205706,spent=205707;
inline void gain(C c,int s,int delta){
    auto& n=value(c,s,seal);
    if(delta<0&&value(c,s,decree,true))return;
    n=std::clamp(n+delta,0,6);
}
inline void penalty(C c,int s){
    if(c->getPet(s).hp<=0)return;
    for(auto& skill:c->getPet(s).skills)if(skill.pp>0)skill.pp=0;
    c->getPet(s).hp=1;
    c->rule_center_.grant_switch_lock(s,1906,s,1,c->roundCount+1);
}
}
