// effect_icon 1756 与 effect_des 230/231，首登检查整队，换下保留。
#include "add12_common.h"
#include "../add12_dragon.h"
STATE_DISPLAY(2141010,"黯龙余恨0","int")
STATE_DISPLAY(2141011,"黯龙余恨1","int")
STATE_DISPLAY(2141020,"堕龙残怨0","int")
STATE_DISPLAY(2141021,"堕龙残怨1","int")
STATE_DISPLAY(2141030,"龙先制轮0","int")
STATE_DISPLAY(2141031,"龙先制轮1","int")
STATE_DISPLAY(2141040,"龙先制值0","int")
STATE_DISPLAY(2141041,"龙先制值1","int")
namespace {
using namespace dragon12;
EffectResult begin(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || !onstage_has_soul_mark(c,a.owner,2141))return EffectResult::kOk;
    int s=a.owner;
    if(!c->plugin_storage.contains(hate+s)){
        int n=0;
        bool twice=false;
        for(auto& p:c->seerRobot[1-s].elfPets){
            if(p.id<=0)continue;
            if(p.elementalAttributes[0]==15||p.elementalAttributes[1]==15)++n;
            twice|=p.id==3809;
        }
        c->plugin_storage[hate+s]=std::min(50,n*(twice?20:10));
    }
    return EffectResult::kOk;
}
EffectResult turn(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || !onstage_has_soul_mark(c,a.owner,2141))return EffectResult::kOk;
    int s=a.owner;
    c->plugin_storage[resentment+s]=std::min(50-count(c,hate+s),c->roundCount+1);
    c->ws.damage_add_pct[s]+=2*count(c,hate+s);
    return EffectResult::kOk;
}
EffectResult initiative(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || !onstage_has_soul_mark(c,a.owner,2141))return EffectResult::kOk;
    int s=a.owner;
    if(add12::read(c,2141030+s)==c->roundCount)c->ws.preemptive_level[s]+=count(c,2141040+s);
    return EffectResult::kOk;
}
EffectResult strike(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || !onstage_has_soul_mark(c,a.owner,2141))return EffectResult::kOk;
    int s=a.owner;
    if(add12::attack(c,s))g_core->deal_pink_damage(c,1-s,20*count(c,resentment+s),DamageKind::FIXED,s);
    return EffectResult::kOk;
}
EffectResult end_phase(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || !onstage_has_soul_mark(c,a.owner,2141))return EffectResult::kOk;
    int s=a.owner,h=c->getPet(s).hp,o=c->getPet(1-s).hp;
    bool high=count(c,resentment+s)+count(c,hate+s)>30;
    if(h>o){
        c->plugin_storage[2141030+s]=c->roundCount+1;
        c->plugin_storage[2141040+s]=high?2:1;
    }
    if(h<o||high){
        int cap=resolve_pet_max_hp(c->getPet(s));
        g_core->heal_amount(c,s,std::min(cap-h,cap/3));
        if(c->getPet(s).hp>h)g_core->deal_pink_damage(c,1-s,c->getPet(s).hp-h,DamageKind::PERCENT_VALUE,s);
    }
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2141,{ADD12_NODE(OPERATION_ENTER_EXIT_STAGE,begin),ADD12_NODE(BATTLE_ROUND_START,turn),
    ADD12_NODE(BATTLE_FIRST_MOVE_RIGHT,initiative),ADD12_USE(strike),ADD12_NODE(BATTLE_ROUND_END,end_phase)})
