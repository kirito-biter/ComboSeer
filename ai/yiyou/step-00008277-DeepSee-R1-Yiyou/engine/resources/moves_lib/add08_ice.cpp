// effect_info 2143/2265/2266/2268；DES 471、472。
#include "common.h"
#include "../add08_common.h"
namespace {
using namespace add08;
EffectResult floorPriority(BattleContext* ctx,const EffectArgs& a){
    int& v=ctx->ws.preemptive_level[a.int_args[0]];
    v=std::max(v,0);
    return EffectResult::kOk;
}
EffectResult ignoreNegative(BattleContext* ctx,const EffectArgs& a){
    latePriority(ctx,a.int_args[0],2143,floorPriority);
    return EffectResult::kOk;
}
EffectResult pierce(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0],n=count(ctx->getPet(s),471);
    if(n>=1)for(int& v:ctx->ws.view_levels[s])v=std::max(v,0);
    if(n>=2)ctx->ws.ignore_shield[s]=true;
    if(n>=3)ctx->ws.attack_credential[s].ignore_damage_limit=true;
    return EffectResult::kOk;
}
EffectResult frost(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=3,2266,a,"攻击比例");
    int s=a.int_args[0];
    grantFrost(ctx,1-s,ctx->ws.getTempAbilityValue(s,NumericalPropertyIndex::PHYSICAL_ATTACK)*a.int_args[2]/100);
    return EffectResult::kOk;
}
EffectResult combo(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=5&&a.int_args[3]>0,2268,a,"基础次数、每档点数、额外次数");
    int s=a.int_args[0];
    int n=a.int_args[2]+count(ctx->getPet(1-s),472)/a.int_args[3]*a.int_args[4];
    if(stat(ctx,s,1))n*=2;
    ctx->ws.combo_count_resolver[s]=[n](BattleContext*){return n;};
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2143,ignoreNegative);
SKILL_EFFECT(2265,pierce);
SKILL_EFFECT(2266,frost);
SKILL_EFFECT(2268,combo);
