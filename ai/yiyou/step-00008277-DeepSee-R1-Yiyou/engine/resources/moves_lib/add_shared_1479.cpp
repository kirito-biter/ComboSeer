// effect_info 1479 / 33403。献祭留下的封属需跨施法者死亡。
#include "common.h"
#include "../hamo_wing_runtime.h"
#include "../monika_runtime.h"
namespace {
EffectResult sacrifice(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=3,1479,a,"封属回合");
    int s=a.int_args[0],t=1-s;
    g_core->clear_stat_boosts(ctx,t);
    g_core->break_round_effects(ctx,t);
    auto& p=ctx->getPet(t);
    g_core->consume_shield(ctx,t,p.shield_bank_.total(),nullptr);
    p.hood_bank_.clear();
    if(wing_layers(p.soulmark_storage)>0)wing_consume_all_layers(ctx,t,ctx->on_stage[t]);
    moni_pub_set(ctx->plugin_storage,kMoniPubNz+t,0);
    g_core->seal_skill(ctx,s,t,1479,true,false,0,a.int_args[2],true,-1,EffectScope::TEAM,false,100,false);
    g_core->force_hp_to_zero(ctx,s,s);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1479,sacrifice);
