#pragma once
#include "common.h"
namespace add02 {
using C = BattleContext;
using A = const EffectArgs &;
using R = EffectResult;
constexpr R ok = R::kOk;
inline bool has(C *c, int s, int sign = 1) {
    for (int x : c->ability_levels[s])
        if (x * sign > 0) return true;
    return false;
}
inline void later(C *c, int s, int id, State st, EffectFn fn, std::vector<int> payload, int duration = 1,
                  int offset = 0) {
    Effect e(id, 0, s, duration, EffectArgs(payload), fn);
    auto ce = std::make_unique<ContinuousEffect>(e, st, s, duration, c->roundCount + offset);
    ce->source_id_ = id;
    c->register_skill_effect(st, s, std::move(ce));
}
inline State after(C *c) {
    return acting_side_is_first(c) ? State::BATTLE_FIRST_AFTER_ACTION : State::BATTLE_SECOND_AFTER_ACTION;
}
} // namespace add02

// 87/1974 在行动后补满全部技能，早于行动结束时的自然扣费，故本招仍少 1 点。
inline EffectResult restore_all_before_cost(BattleContext* ctx, int owner, int id) {
    const State st = ctx->is_second_mover(owner) ? State::BATTLE_SECOND_AFTER_ACTION
                                                 : State::BATTLE_FIRST_AFTER_ACTION;
    Effect e(id, 0, owner, -1, EffectArgs(std::vector<int>{owner}),
             [](BattleContext* b, const EffectArgs& payload) {
                 const int side = payload.int_args[0];
                 for (int i = 0; i < 5; ++i)
                     g_core->pp_restore_slot(b, side, b->on_stage[side], i);
                 return EffectResult::kOk;
             });
    auto ce = std::make_unique<ContinuousEffect>(e, st, owner, 1, ctx->roundCount);
    ce->source_id_ = id;
    ctx->register_skill_effect(st, owner, std::move(ce));
    return EffectResult::kOk;
}
