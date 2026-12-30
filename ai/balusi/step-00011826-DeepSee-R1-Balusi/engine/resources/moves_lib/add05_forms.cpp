// effect_info 2062–2066 / 2078 / 1725，印记与湮灭遵循 effect_des 234–236。
// https://wiki.biligame.com/seer/圣谕邪魇
#include "foe_bound.h"
#include "common.h"
#include "../add05_rules.h"
namespace {
using namespace add05;
EffectResult purge(C c,Arg a){
    int s=a.int_args[0],t=1-s;
    bool has=(c->has_round_effects(t)||c->rule_center_.has_round_type(t)),boost=up(c,t);
    bool cut=has&&g_core->break_round_effects(c,t)==BreakResult::SUCCESS;
    bool rev=boost&&g_core->stat_boost_reversal(c,t)==StatReversalResult::REVERSED;
    if(cut)layer(c,s,0);
    if(rev)layer(c,s,1);
    if((has&&boost)||(has&&!cut)||(boost&&!rev))annihilate(c,s,1);
    return ok;
}
EffectResult light(C c,Arg a){
    const int s=a.int_args[0];
    // 2063 切到圣谕。2148 的下次攻击加成只由登场或实际换形触发。
    if(value(c,s,form)!=0)change(c,s,0);
    return ok;
}
EffectResult night(C c,Arg a){change(c,a.int_args[0],1);return ok;}
EffectResult gate(C c,Arg a){
    int s=a.int_args[0];
    if(value(c,s,form))foe_bound::in_rounds(c,s,2065,SealKind::SEAL_ATTRIBUTE,2,false);
    else random_two(c,s,2065);
    return ok;
}
EffectResult drain(C c,Arg a){
    int s=a.int_args[0];
    if(absorb(c,s,a.int_args[2])<180)layer(c,s,!value(c,s,form));
    return ok;
}
EffectResult all_pairs(C c,Arg a){annihilate(c,a.int_args[0],3);return ok;}
EffectResult echo(C c,Arg a){
    int s=a.int_args[0];
    if(value(c,1-s,stamp)==c->roundCount){
        int pct=a.int_args[2]*(100+(c->is_second_mover(s)?a.int_args[3]:0));
        int n=value(c,1-s,previous)*pct/10000;
        if(n>0)g_core->deal_pink_damage(c,1-s,n,DamageKind::PERCENT_VALUE,s);
    }
    return ok;
}
}
SKILL_EFFECT(2062,purge)
SKILL_EFFECT(2063,light)
SKILL_EFFECT(2064,night)
SKILL_EFFECT(2065,gate)
SKILL_EFFECT(2078,drain)
SKILL_EFFECT(2066,all_pairs)
SKILL_EFFECT(1725,echo)
