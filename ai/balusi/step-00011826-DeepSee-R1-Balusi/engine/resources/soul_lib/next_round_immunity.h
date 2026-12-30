#pragma once
#include "common.h"

// 下 N 回合免疫：原始轮数不包含登记轮。技能免疫和魂免仍走各自原来的通道。
inline void grant_next_anomaly_immunity(BattleContext* ctx, int owner, int rounds,
                                         int source, int effect, bool soul) {
    const int start = ctx->round_effect_start_round(owner, rounds, EffectWindowKind::NextRounds);
    ctx->rule_center_.grant_immune(owner, static_cast<int>(ImmunityType::ANOMALY),
        coverage_all(), 0, rounds, start, source, soul, EffectScope::ON_STAGE, -1, 0, effect);
}
