// effect_info 692。致命一击指暴击（effect_des 42、47、57）。
// 在挡伤阶段读经过免减、锁伤的红伤，直接扣除对手等量体力。
#include "common.h"
#include "../swarm66A.h"

namespace {
EffectResult reflect_critical(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(args.int_count >= 3, 692, args, "缺回合数");
    const int owner = args.int_args[0], rounds = args.int_args[2];
    const int start = ctx->round_effect_start_round(owner, rounds);
    const int epoch = ctx->round_effect_valid_id[owner];
    register_round_effect(ctx, State::BATTLE_ROUND_START, owner, 692, rounds, {owner},
        [](BattleContext*, const EffectArgs&) { return EffectResult::kOk; });
    ctx->register_damage_effect(DamagePhase::BLOCK, owner, DamageEffectCategory::BLOCK,
        [start, rounds, epoch](BattleContext* c, int s) {
            auto& d = c->resolvedDamage;
            if (c->roundCount < start || c->roundCount >= start + rounds
                || c->round_effect_valid_id[s] != epoch || d.defenderId != s || !d.isCrit
                || !d.isRed || d.skip_routine_block || d.final <= 0
                || c->ws.attack_credential[1-s].ignore_attack_immunity) return;
            const int reflected = d.final;
            d.final = 0;
            if(!stars66::frostArmor(c,1-s))g_core->deal_true_damage(c, 1-s, reflected, s);
        });
    return EffectResult::kOk;
}
}
SKILL_EFFECT(692, reflect_critical);
