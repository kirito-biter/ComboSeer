// https://wiki.biligame.com/seer/精灵:3541
// effect_info / moves 参数，实战依据见 docs/add-06.md
#include "common.h"
#include <primitives/battle_primitives.h>
namespace {
EffectResult gamble(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0], n = a.int_args[2];
    for (auto type :
         {EventType::EVENT_HIT, EventType::EVENT_SKILL_INVALID, EventType::EVENT_SKILL_ARMOR_RESOLVED}) {
        c->event_center_.register_watcher(
            type, s, c->roundCount, 1, false,
            [s, n](BattleContext *w, const BattleEvent &e) {
                auto &armor = w->getPet(s).on_stage_storage[1313];
                if (e.type == EventType::EVENT_SKILL_ARMOR_RESOLVED) {
                    if (e.target == s)
                        armor = w->roundCount;
                    return;
                }
                if (e.actor != s)
                    return;
                if (e.type == EventType::EVENT_HIT) {
                    // 31662 的威力为 0，仅结算行参指定的固定伤害。压掉公式的最低红伤。
                    w->ws.hit_invalid_zero_damage[s] = true;
                    if (!w->ws.hit_invalid_detected[s])
                        g_core->fixed_damage(w, 1 - s, n);
                } else if (any_int_or(armor, -1) != w->roundCount) {
                    w->grant_skill_invalid(s, 1 - s, -1, 1313, SealKind::SEAL_ALL, 1, 0, false,
                                           EffectScope::TEAM);
                    g_core->force_hp_to_zero(w, s, s);
                }
            },
            WatcherScope::ON_STAGE, c->watcher_valid_id[s]);
    }
    return EffectResult::kOk;
}
EffectResult weak(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0], t = 1 - s;
    int atk[2] = {c->ws.skill_element_view[s][0], c->ws.skill_element_view[s][1]};
    int def[2] = {c->ws.view_elementalAttributes[t][0], c->ws.view_elementalAttributes[t][1]};
    double k = g_core->restraint_multiplier(atk, def);
    if (k < 1) {
        auto &v = c->getPet(s).on_stage_storage[2458];
        if (!v.has_value())
            c->register_pink_damage_effect(PinkDamagePhase::AMP, s, [](BattleContext *w, int side) {
                auto &p = w->resolvedPink;
                auto *amp =
                    std::any_cast<std::pair<int, double>>(&w->getPet(side).on_stage_storage[2458]);
                if (amp && p.actor == side && amp->first == w->roundCount)
                    p.final += int(p.final * amp->second);
            });
        v = std::make_pair(int(c->roundCount), 1 - k);
    }
    return EffectResult::kOk;
}
} // namespace
SKILL_EFFECT(1313, gamble);
SKILL_EFFECT(2458, weak);
