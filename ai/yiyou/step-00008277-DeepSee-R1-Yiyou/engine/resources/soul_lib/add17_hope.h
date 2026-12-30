#pragma once
#include "../add17_hope.h"
namespace hope17 {
inline EffectResult enter(BattleContext *c, const EffectArgs &a) {
    entry(c, resolve_owner_from_args(c, a));
    return EffectResult::kOk;
}
inline EffectResult after(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a);
    auto &p = c->getPet(s);
    if (any_int_or(p.on_stage_storage[entryRound], -1) == c->roundCount &&
        any_int_or(p.on_stage_storage[reflected], -1) != c->roundCount)
        g_core->heal_amount(c, s, resolve_pet_max_hp(p) / 3);
    return EffectResult::kOk;
}
inline EffectResult begin(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a);
    auto &x = c->getPet(s).elementalAttributes;
    auto &y = c->getPet(1 - s).elementalAttributes;
    if (g_core->restraint_multiplier(y.data(), x.data()) > 1)
        for (int &v : c->ws.damage_reduce_add[s])
            if (!v) {
                v = 50;
                break;
            }
    bool advantage = g_core->restraint_multiplier(x.data(), y.data()) > 1;
    if (advantage)
        g_core->pp_restore(c, s, 1, false);
    c->getPet(s).on_stage_storage[238696] = int(advantage);
    return EffectResult::kOk;
}
inline EffectResult priority(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a);
    c->ws.preemptive_level[s] += any_int_or(c->getPet(s).on_stage_storage[238696]);
    return EffectResult::kOk;
}
inline void mature(BattleContext *c, int s, int slot) {
    c->register_damage_effect(
        DamagePhase::REDUCE_PCT, s, DamageEffectCategory::MITIGATE,
        [](BattleContext *b, int side) {
            auto &d = b->resolvedDamage;
            if (d.defenderId == side)
                d.reduce_extra(25);
        },
        EffectScope::TEAM, BattleCallbackCopy::Audited);
    c->register_pink_damage_effect(
        PinkDamagePhase::REDUCE_EXTRA, s,
        [](BattleContext *b, int side) {
            auto &d = b->resolvedPink;
            if (d.target == side)
                d.final = d.final * 75 / 100;
        },
        EffectScope::TEAM, BattleCallbackCopy::Audited);
    c->event_center_.register_watcher(
        EventType::EVENT_ANOMALY_APPLIED, s, c->roundCount, 0, false,
        [=](BattleContext *b, const BattleEvent &e) {
            if (e.target != s)
                return;
            auto &v = b->seerRobot[s].elfPets[slot].soulmark_storage[lastBreak];
            if (any_int_or(v, -1) != b->roundCount) {
                v = b->roundCount;
                g_core->break_round_effects(b, 1 - s);
            }
        },
        WatcherScope::TEAM, 0, 2386, BattleCallbackCopy::Audited);
}
} // namespace hope17
