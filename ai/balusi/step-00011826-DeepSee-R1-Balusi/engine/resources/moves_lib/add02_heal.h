#pragma once
#include "common.h"
#include <primitives/add02_skill_heal.h>
namespace skill_heal {
inline EffectResult arm(BattleContext *ctx, const EffectArgs &a) {
    int s = a.int_args[0];
    if (ctx->watcher_valid_id[1 - s] != a.int_args[2]) return EffectResult::kOk;
    auto &slot = ctx->getPet(s).on_stage_storage[key + a.int_args[1]];
    slot = Block{ctx->roundCount, ctx->round_effect_valid_id[s], a.int_args[2], a.int_args[3]};
    return EffectResult::kOk;
}
inline void block(BattleContext *ctx, int s, int id, int rounds, int denominator, EffectScope scope = EffectScope::ON_STAGE) {
    if (bound(id)) {
        const int target = 1 - s;
        if (id == 1449) ctx->getPet(target).on_stage_storage[denominator_key] = denominator;
        const int start = ctx->round_effect_start_round(s, rounds);
        const int handle = ctx->rule_center_.grant_carrier(target, id, rounds, start,
                                        EffectScope::ON_STAGE, ctx->round_effect_valid_id[target]);
        // 封疗的绝对窗在下一轮已无效，其载体也必须退出可断列表。
        // 在最后一轮完成时撤回同一张票，重施按来源刷新，避免误断过期效果。
        const State st = State::BATTLE_ROUND_COMPLETION;
        Effect end(id, 0, target, 0, EffectArgs(std::vector<int>{target,handle,start+rounds-1}),
            [](BattleContext* b,const EffectArgs& a) {
                if(b->roundCount==a.int_args[2])b->rule_center_.revoke(a.int_args[1]);
                return EffectResult::kOk;
            });
        auto node = std::make_unique<ContinuousEffect>(end, st, target, 1, start + rounds - 1);
        node->source_id_ = id;
        ctx->register_skill_effect(st, target, std::move(node));
        return;
    }
    std::vector<int> args{s, denominator > 0 ? convert : deny, ctx->watcher_valid_id[1 - s], denominator};
    if (scope == EffectScope::ON_STAGE) {
        const int start = register_round_effect(ctx, State::BATTLE_ROUND_START, s, id, rounds, args, arm);
        if (start == ctx->roundCount) arm(ctx, EffectArgs(args));
        return;
    }
    const auto start = ctx->round_effect_start_round(s, rounds);
    const auto st = State::BATTLE_ROUND_START;
    Effect tick(id, 0, s, rounds, EffectArgs(args), arm);
    auto ce = std::make_unique<ContinuousEffect>(tick, st, s, rounds, start);
    ce->source_id_ = id;
    ce->scope_ = scope;
    ctx->register_skill_effect(st, s, std::move(ce));
    if (start == ctx->roundCount) arm(ctx, EffectArgs(args));
}
} // namespace skill_heal
