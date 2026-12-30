// 2488/2489/2491 同 2490 使用神灵系结算视图，不改技能原系别。
#include "common.h"
#include "../add09_viers.h"
namespace {
using namespace viers09;
EffectResult reward09(BattleContext* c,int s,bool grant){
    if(grant){
        c->ws.preemptive_level[s]+=3;
        c->ws.skill_element_grant[s][0]=223;
        c->ws.skill_element_grant[s][1]=0;
        c->ws.skill_element_grant_valid[s]=true;
        c->ws.force_involve[s]=true;
    }
    return EffectResult::kOk;
}
EffectResult sand09(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    return reward09(c,s,previous(c,current(c,s).truth));
}
EffectResult white09(BattleContext* c,const EffectArgs& a){
    bool active=false;
    for(int s:{0,1})for(int i=0;i<=kOfficialAbnormalStatusMaxId;i++)
        active|=g_core->has_active_anomaly(c,s,i);
    return reward09(c,a.int_args[0],active);
}
EffectResult free09(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    return reward09(c,s,previous(c,current(c,s).zero));
}
}
SKILL_EFFECT(2488,sand09)
SKILL_EFFECT(2489,white09)
SKILL_EFFECT(2491,free09)
