// 官方 effect_info 705、714、904、1619。见场景 9231。
#include "limited_skill.h"
namespace {
constexpr auto ok = EffectResult::kOk;
EffectResult swap_hp(BattleContext* ctx, const EffectArgs& a) {
    EFFECT_ARG_GUARD(ctx && a.int_count >= 2, 705, a, "互换双方当前体力");
    auto& x = ctx->getPet(a.int_args[0]);
    auto& y = ctx->getPet(a.int_args[1]);
    if (x.hp > 0 && y.hp > 0) {
        // 体力交换不按治疗或伤害结算，也不能超过接收方上限。
        const int old = x.hp;
        x.hp = std::min(y.hp, max_hp_of(ctx, a.int_args[0]));
        y.hp = std::min(old, max_hp_of(ctx, a.int_args[1]));
    }
    return ok;
}

EffectResult priority_and_clear(BattleContext* ctx, const EffectArgs& a) {
    EFFECT_ARG_GUARD(ctx && a.int_count >= 3, 714, a, "先制加值");
    const int s=a.int_args[0], t=1-s;
    if (ctx->currentState == State::BATTLE_FIRST_MOVE_RIGHT) {
        if (std::ranges::any_of(ctx->ability_levels[t], [](int v){ return v>0; }))
            ctx->ws.preemptive_level[s] += a.int_args[2];
    } else {
        g_core->clear_stat_boosts_as(ctx,t,s);
    }
    return ok;
}

EffectResult sacrifice(BattleContext* ctx, const EffectArgs& a) {
    EFFECT_ARG_GUARD(ctx && a.int_count >= 5, 904, a, "免异常次数、盾值、封属回合");
    const int s=a.int_args[0], t=1-s, count=a.int_args[2], shield=a.int_args[3], rounds=a.int_args[4];
    auto& self=ctx->getPet(s);
    if (self.hp<=0) return ok;
    g_core->break_round_effects(ctx,t);
    ctx->grant_immunity(s, ImmunityType::ANOMALY, coverage_all(), 0, 0, 904,
                      false, EffectScope::TEAM, count, 904);
    limited_skill::watch(ctx,s,904,EventType::EVENT_ENTER_STAGE,WatcherScope::TEAM,0,
        [s,t,shield,rounds](BattleContext* b,const BattleEvent& e){
            if (e.actor!=s) return false;
            b->getPet(s).shield_bank_.add(0,shield,904,0);
            g_core->seal_skill(b,s,t,904,true,false,0,rounds,true,-1,
                               EffectScope::ON_STAGE,false,100,false);
            return true;
        });
    self.hp=0;
    g_core->defeat_pet(ctx,s,ctx->on_stage[s],t,DefeatCause::HP_CONSUME);
    return ok;
}

EffectResult imitate(BattleContext* ctx, const EffectArgs& a) {
    EFFECT_ARG_GUARD(ctx && a.int_count >= 2, 1619, a, "复制本回合对手已释放的技能");
    const int s=a.int_args[0], t=1-s, k=ctx->executing_skill_slot(t);
    // 没有已释放的招式或对方也是复制招时，走未触发分支，避免双方递归复制。
    if (executed_skill_this_round(ctx,t) && k>=0 && k<5 &&
        !std::ranges::any_of(ctx->getPet(t).skills[k].rawEffectRecords,
                             [](const auto& r){return r.effect_id==1619;}) &&
        roll_skill_percent(*ctx,1619,0,s,t,50)) {
        ctx->ws.skill_effect_source[s]={true,t,k};
    } else {
        g_core->heal_amount(ctx,s,max_hp_of(ctx,s)/2);
        for(int i=0;i<BattleContext::kAbilityLevelSlotCount;++i) g_core->stat_drop(ctx,t,i,1,s);
    }
    return ok;
}
}
SKILL_EFFECT(705,swap_hp)
SKILL_EFFECT(714,priority_and_clear)
SKILL_EFFECT(904,sacrifice)
SKILL_EFFECT(1619,imitate)
