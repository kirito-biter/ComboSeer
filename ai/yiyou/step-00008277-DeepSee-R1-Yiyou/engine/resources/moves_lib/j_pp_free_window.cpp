// J184 PP 自由窗族 —— effect 2232（1 宏 10 载体）
//
// 行清单（DB moves.side_effect 含 2232 的全载体，2026-10-07）：
//   官方模板「下{0}回合使用技能不受PP值限制」，arg_count=1=args_num；
//   全载体切片 = arg 数组末位（2232 均居 se 末位，arg_count(2232)=1）：
//     28867 欑壑孽海[2] / 28957 不朽荣光[1] / 28958 崩坏圣堂[1] / 29017 荒宇神悼[3] /
//     29074 岩崖崩坍[1] / 29263 闭目灵视[2] / 37762 无止星途[1] / 37764 渐近审判号[1] /
//     37787 登神日讴歌[1] / 38398 玄冰崩陨[3] —— {0}∈{1,2,3} 自洽。
//
// 2232 选招在 ROUND_START 前。上一轮结束后更新本招自己的可用性，
// 避免覆盖魂印的 ignore_pp。切换与断回合立刻移除本来源。
#include "limited_skill.h"
namespace {
void clear_pp_window(BattleContext* ctx,int s,int slot){
    for(auto& m:ctx->seerRobot[s].elfPets[slot].skills)m.remove_usability_effect(2232);
}
EffectResult update_pp_window(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    if(ctx->roundCount>=a.int_args[1])clear_pp_window(ctx,s,ctx->on_stage[s]);
    else for(auto& m:ctx->getPet(s).skills)m.register_usability_effect(2232,SkillUsabilityEffectType::IgnorePP);
    return EffectResult::kOk;
}
EffectResult free_pp(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=3,2232,a,"缺回合数");
    int s=a.int_args[0],slot=ctx->on_stage[s],n=a.int_args[2];
    if(n<=0)return EffectResult::kOk;
    State st=State::BATTLE_OLD_ROUND_END_2;
    Effect fx(2232,0,s,n+1,EffectArgs(std::vector<int>{s,ctx->roundCount+n}),update_pp_window);
    auto ce=std::make_unique<ContinuousEffect>(fx,st,s,n+1,ctx->roundCount);
    ce->source_id_=2232;
    ctx->register_skill_effect(st,s,std::move(ce));
    limited_skill::watch(ctx,s,2232,EventType::EVENT_BREAK,WatcherScope::ON_STAGE,n+1,
        [s,slot](BattleContext* b,const BattleEvent& e){
            if(e.target!=s)return false;
            clear_pp_window(b,s,slot);
            return true;
        });
    limited_skill::watch(ctx,s,2232,EventType::EVENT_ENTER_STAGE,WatcherScope::TEAM,n+1,
        [s,slot](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s)return false;
            clear_pp_window(b,s,slot);
            return true;
        });
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2232,free_pp)
