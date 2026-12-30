// effect_info 1119/1852/2157，原库38548/29463/38549，实走见 docs/add-20.log。
#include "common.h"
namespace {
EffectResult purge(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=4,1119,a,"需要回合和先制");
    const auto p=a.int_args;
    int mine=g_core->clear_stat_boosts(ctx,p[0]);
    int theirs=g_core->clear_stat_boosts(ctx,p[1]);
    if(mine>0||theirs>0)
        register_next_rounds_effect(ctx,State::BATTLE_FIRST_MOVE_RIGHT,p[0],1119,p[2],
                                    {p[0],p[1],p[3]},effect_move_right_priority_bonus);
    return EffectResult::kOk;
}
EffectResult ritual(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=3,1852,a,"需要强化量");
    int s=a.int_args[0];
    for(int i=0;i<6;++i)if(ctx->ability_levels[s][i]>0){
        g_core->clear_stat_boosts(ctx,s);
        return EffectResult::kOk;
    }
    all_stats_up(ctx,s,a.int_args[2]);
    return EffectResult::kOk;
}
EffectResult defence_view(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    auto& v=ctx->ws.view_levels[s];
    if(v[2]<=0&&v[3]<=0)return EffectResult::kOk;
    for(int i=0;i<2;++i)v[i]=std::min(6,v[i]+std::max(0,v[i+2]));
    ctx->ws.skill_power_view[s]+=0; // 仅要求按新视图重算，不改面板威力
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1119,purge)
SKILL_EFFECT(1852,ritual)
SKILL_EFFECT(2157,defence_view)
