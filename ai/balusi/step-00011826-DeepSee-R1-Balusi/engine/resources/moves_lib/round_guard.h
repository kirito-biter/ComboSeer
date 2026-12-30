#pragma once
#include "common.h"

// 三种减伤共用施放者的回合窗。重放刷新期限，只登记一次伤害回调。
// 回合类条目让消回合命中，登记时的版本让管线在消除后立即停止。
namespace round_guard {
template<int Id>
EffectResult apply(BattleContext* ctx, const EffectArgs& args, EffectFn handler) {
    // 回合开始的单参条目只标记可被消除的期限，真实伤害由下面的管线结算。
    // 复用原注册函数，克隆时仍能比对 408 的函数身份，参数只含按值保存的整型。
    if (args.int_count == 1) return EffectResult::kOk;
    if (!ctx || !args.int_args || args.int_count < 4) return EffectResult::kOk;
    const int self = args.int_args[0], rounds = args.int_args[2], amount = args.int_args[3];
    if (self < 0 || self > 1 || rounds <= 0 || amount <= 0) return EffectResult::kOk;
    const int start = register_round_effect(ctx, State::BATTLE_ROUND_START, self, Id, rounds,
        {self}, handler);
    auto& state = ctx->getPet(self).on_stage_storage;
    static constexpr int key = 990000000 + Id * 100 + 20;
    state[key + 1] = start;
    state[key + 2] = start + rounds;
    state[key + 3] = ctx->round_effect_valid_id[self];
    // 408 原有契约是首次给定减免量，此后重放只延长或重置窗口。
    if constexpr (Id == 408) {
        if (!state.try_emplace(key, amount).second) return EffectResult::kOk;
    } else if (!state.insert_or_assign(key, amount).second) {
        return EffectResult::kOk;
    }
    constexpr auto phase = Id == 125 ? DamagePhase::CAP :
                           Id == 408 ? DamagePhase::REDUCE_FLAT : DamagePhase::EXTRA_REDUCE;
    ctx->register_damage_effect(phase, self, DamageEffectCategory::MITIGATE,
        [](BattleContext* c, int owner) {
            auto& d = c->resolvedDamage;
            if (d.defenderId != owner || !d.isRed || d.final <= 0) return;
            const auto& data = c->getPet(owner).on_stage_storage;
            if (!data.count(key) || c->roundCount < any_int_or(data.at(key + 1)) ||
                c->roundCount >= any_int_or(data.at(key + 2)) ||
                c->round_effect_valid_id[owner] != any_int_or(data.at(key + 3))) return;
            const int value = any_int_or(data.at(key));
            if constexpr (Id == 125) {
                if (d.attackerId >= 0 && d.attackerId <= 1 &&
                    c->ws.attack_credential[d.attackerId].ignore_damage_limit) return;
                d.final = std::min(d.final, value);
            } else if constexpr (Id == 408) {
                d.final = std::max(0, d.final - value);
            } else if (!d.isDirect) {
                d.reduce_extra(value);   // 1984 原文「额外减少」
            }
        }, EffectScope::ON_STAGE, BattleCallbackCopy::Audited);
    return EffectResult::kOk;
}
} // namespace round_guard
