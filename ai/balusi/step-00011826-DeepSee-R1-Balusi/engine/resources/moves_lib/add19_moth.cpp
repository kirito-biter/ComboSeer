// effect_info 2248、2506。火虫 132 的两个分量见 skill_types。
#include "common.h"
#include "../add19_state.h"
namespace {
EffectResult restore_after_cost(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=3,2248,a,"恢复比例");
    int s=a.int_args[0],j=ctx->roundChoice[s][1];
    if(j<0||j>=5)return EffectResult::kOk;
    int n=ctx->getPet(s).skills[j].pp*a.int_args[2]/100;
    for(int i=0;i<5;++i)if(i!=j&&n>0)g_core->pp_restore_points(ctx,s,i,n);
    return EffectResult::kOk;
}
// ACTION_END 紧接正式扣费，读取该次实际剩余 PP（含增耗、零耗和反转）。
EffectResult restore(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=3,2248,a,"恢复比例");
    const int s=a.int_args[0];
    const State phase=ctx->is_second_mover(s)?State::BATTLE_SECOND_ACTION_END:State::BATTLE_FIRST_ACTION_END;
    register_round_effect(ctx,phase,s,2248,1,{s,1-s,a.int_args[2]},restore_after_cost);
    return EffectResult::kOk;
}
EffectResult ash(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    auto& p=ctx->getPet(s);
    auto& el=p.elementalAttributes;
    if(el[0]==132)el={225,0};
    else if(el[0]==3)el={el[1],0};
    else if(el[1]==3)el[1]=0;
    add19::set(p,"告天堂的残灰",1);
    return EffectResult::kOk;
}
SKILL_EFFECT(2248,restore)
SKILL_EFFECT(2506,ash)
}
