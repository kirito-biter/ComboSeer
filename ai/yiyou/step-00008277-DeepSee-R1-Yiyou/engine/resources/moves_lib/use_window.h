#pragma once
#include "common.h"

// 官方词条313：后手附加的回合类，当回合无法直接触发收益才 +1。
// 行动后结算的「每回合使用技能」当回合就有收益，先后手都从当回合起算。
// seer-fight-lab 玛洛迪斯篇 M1-4 同一口径：后手再加一回合会多打一次。
inline void register_window_from_now(BattleContext* ctx, State state, int owner, int id,
                                     int rounds, std::vector<int> payload, EffectFn tick) {
    Effect e(id, 0, owner, rounds, EffectArgs(std::move(payload)), tick);
    auto entry = std::make_unique<ContinuousEffect>(e, state, owner, rounds, ctx->roundCount);
    entry->source_id_ = id;
    ctx->register_skill_effect(state, owner, std::move(entry));
}

// 自己本次用招即可取得收益（313）。对手用技才触发的 861、1299 另走延后窗。
template<EffectFn Tick>
inline void register_cast_window(BattleContext* ctx, State state, int owner, int id,
                                 int rounds, std::vector<int> payload) {
    register_window_from_now(ctx, state, owner, id, rounds, std::move(payload), Tick);
}

// 对手已经行动时，TimedBucket 只看过期时间，
// 因此后手顺延的外窗还要检查起点。把首轮放在载荷末尾，不改变现有参数下标。
template<EffectFn Tick>
inline void register_use_window(BattleContext* ctx, State state, int owner, int id,
                                int rounds, std::vector<int> payload) {
    payload.push_back(ctx->round_effect_start_round(owner, rounds));
    register_round_effect(ctx, state, owner, id, rounds, std::move(payload),
        [](BattleContext* c, const EffectArgs& args) {
            if (c->roundCount < args.int_args[args.int_count - 1]) return EffectResult::kOk;
            return Tick(c, args);
        });
}
