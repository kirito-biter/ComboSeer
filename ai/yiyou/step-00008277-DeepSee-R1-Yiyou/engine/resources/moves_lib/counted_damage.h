#pragma once
#include "common.h"
#include <cstdio>

// 同一效果只有一份「下 N 次」。本次在场只接一次管线，后续施放刷新次数和参数。
// 计数归实际精灵所有，克隆按值复制，换下时与 ON_STAGE 管线一起失效。
namespace counted_damage {
using Charge = std::pair<int, int>; // 剩余次数、该次施放的点数或百分比
constexpr int key(int effect) { return 990000000 + effect * 100 + 7; }

inline bool arm(BattleContext* ctx, int owner, int effect, int count, int value) {
    auto& storage = ctx->getPet(owner).on_stage_storage;
    return storage.insert_or_assign(key(effect), Charge{count, value}).second;
}

inline Charge* pending(BattleContext* ctx, int owner, int effect) {
    auto& storage = ctx->getPet(owner).on_stage_storage;
    auto it = storage.find(key(effect));
    if (it == storage.end()) return nullptr;
    auto* entry = std::any_cast<Charge>(&it->second);
    return entry && entry->first > 0 ? entry : nullptr;
}

inline bool display(const std::any& stored, DecodedValue& out) {
    const auto* p = std::any_cast<Charge>(&stored);
    if (!p) return false;
    std::snprintf(out.text, sizeof(out.text), "%d", p->first);
    return true;
}

// 897、1794 原文「额外减少」，独立累乘；其余为通用减伤；1162 为点数减伤。
template<int Id>
void reduce(BattleContext* ctx, int owner, int count, int value) {
    if (!arm(ctx, owner, Id, count, value)) return;
    constexpr auto phase = Id == 1162 ? DamagePhase::REDUCE_FLAT : DamagePhase::REDUCE_PCT;
    ctx->register_damage_effect(phase, owner, DamageEffectCategory::MITIGATE,
        [](BattleContext* c, int side) {
            auto& d = c->resolvedDamage;
            if (d.defenderId != side || !d.isRed || d.final <= 0 || (Id == 897 && d.isDirect)) return;
            auto* charge = pending(c, side, Id);
            if (!charge) return;
            --charge->first;
            if constexpr (Id == 1162) d.final = std::max(0, d.final - charge->second);
            else if constexpr (Id == 897 || Id == 1794) d.reduce_extra(charge->second);
            else d.reduce_general(charge->second);
        }, EffectScope::ON_STAGE, BattleCallbackCopy::Audited);
}
} // namespace counted_damage
