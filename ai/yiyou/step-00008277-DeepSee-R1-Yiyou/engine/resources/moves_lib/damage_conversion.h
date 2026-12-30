#pragma once
#include "common.h"

// 《时点一览》5.1 规范挡伤、术语一“伤转体”。只转换挡伤点尚存在的红伤，
// 不等受击事件，故护盾不消耗，也不会把粉伤、真伤算进来。回血仍走减疗/封回血。
namespace damage_conversion {
inline void install(BattleContext* ctx, int owner, int start, int rounds,
                    int counter = 0, int charges = 0, bool attacks_only = false) {
    if (counter) {
        auto& state = ctx->getPet(owner).on_stage_storage;
        auto [it, inserted] = state.insert_or_assign(counter, charges);
        if (!inserted) return;  // 同源再用刷新，旧回调仍在。下场时计数和回调一起清。
    }
    const int epoch = ctx->round_effect_valid_id[owner];
    ctx->register_damage_effect(DamagePhase::BLOCK, owner, DamageEffectCategory::BLOCK,
        [owner, start, rounds, counter, epoch, attacks_only](BattleContext* c, int) {
            auto& hit = c->resolvedDamage;
            if (hit.defenderId != owner || !hit.isRed || hit.final <= 0 || hit.isDirect
                || c->roundCount < start) return;
            // 时点一览 §5.1 第15项，128、1314 只写攻击伤害，属性伤害不消耗次数。
            if (attacks_only && hit.skip_routine_block) return;
            if (counter) {
                auto& storage = c->getPet(owner).on_stage_storage;
                auto it = storage.find(counter);
                if (it == storage.end()) return;
                auto* left = std::any_cast<int>(&it->second);
                if (!left || *left <= 0) return;
                --*left;
            } else if (c->roundCount >= start + rounds || c->round_effect_valid_id[owner] != epoch) {
                return;
            }
            const int amount = hit.final;
            hit.final = 0;
            g_core->heal_amount(c, owner, amount);
        }, EffectScope::ON_STAGE, BattleCallbackCopy::Audited);
}
// 「N 回合内」窗口：伤害回调不在时点桶里，另挂一条同寿命的回合类登记，断回合才认得到它。
inline void install_rounds(BattleContext* ctx, int owner, int id, int start, int rounds, bool attacks_only = false) {
    Effect marker(id, 0, owner, rounds, EffectArgs(std::vector<int>{owner}),
        [](BattleContext*, const EffectArgs&) { return EffectResult::kOk; });
    auto entry = std::make_unique<ContinuousEffect>(marker, State::BATTLE_ROUND_START, owner, rounds, start);
    entry->source_id_ = id;
    ctx->register_skill_effect(State::BATTLE_ROUND_START, owner, std::move(entry));
    install(ctx, owner, start, rounds, 0, 0, attacks_only);
}
}
