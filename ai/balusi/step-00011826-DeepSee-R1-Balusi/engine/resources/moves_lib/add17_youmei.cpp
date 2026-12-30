// effect_info 2042–2046、2048–2049，场景11700。临界值按实际红伤严格比较。
#include "common.h"
#include "../add17_common.h"
namespace {
using namespace a17;
template <int id> EffectResult threshold(BattleContext *c, const EffectArgs &a) {
    auto v = a.int_args;
    int s = v[0], t = 1 - s;
    const auto &d = c->resolvedDamage;
    if (d.attackerId != s || (id == 2048 ? d.final >= v[2] : d.final <= v[2]))
        return ok;
    auto &p = c->getPet(t);
    bool full = signs(p) >= v[4];
    if (full)
        p.soulmark_storage.erase(213800);
    if constexpr (id == 2048)
        immune(c, s, v[3] + (full ? v[5] : 0), id, EffectScope::TEAM);
    else if (full)
        g_core->deal_true_damage(c, t, v[3], s);
    else
        g_core->deal_pink_damage(c, t, v[3], DamageKind::FIXED, s);
    return ok;
}
template <int id> EffectResult youmei(BattleContext *c, const EffectArgs &a) {
    auto v = a.int_args;
    int s = v[0], t = 1 - s;
    auto &p = c->getPet(t);
    if constexpr (id == 2042) {
        auto r = g_core->break_round_effects(c, t);
        if (r == BreakResult::SUCCESS)
            status(c, s, v[2], ChanceSource::Skill);
        if (r == BreakResult::NO_EFFECTS)
            add(p, v[3]);
    }
    if constexpr (id == 2043)
        if (signs(p) >= 2)
            ++c->ws.preemptive_level[s];
    if constexpr (id == 2044)
        if (!c->has_any_active_abnormal_status(t))
            add(p, v[2]);
    if constexpr (id == 2045)
        if (!c->crit_happened[s] && signs(p))
            c->getPet(s).on_stage_storage[204500] = signs(p) / v[2] * v[3];
    if constexpr (id == 2046)
        if (c->crit_happened[s])
            g_core->heal_amount(c, s, max_hp_of(c, s) / v[3] * (signs(p) / v[2]));
    if constexpr (id == 2048 || id == 2049) {
        State st =
            c->is_second_mover(s) ? State::BATTLE_SECOND_AFTER_ACTION : State::BATTLE_FIRST_AFTER_ACTION;
        Effect e(id, 0, s, -1, EffectArgs(std::vector<int>(v, v + a.int_count)), &threshold<id>);
        auto ce = std::make_unique<ContinuousEffect>(e, st, s, 1, c->roundCount);
        ce->source_id_ = id;
        c->register_skill_effect(st, s, std::move(ce));
    }
    return ok;
}
} // namespace
static constexpr auto &move2042 = youmei<2042>;
SKILL_EFFECT(2042, move2042)
static constexpr auto &move2043 = youmei<2043>;
SKILL_EFFECT(2043, move2043)
static constexpr auto &move2044 = youmei<2044>;
SKILL_EFFECT(2044, move2044)
static constexpr auto &move2045 = youmei<2045>;
SKILL_EFFECT(2045, move2045)
static constexpr auto &move2046 = youmei<2046>;
SKILL_EFFECT(2046, move2046)
static constexpr auto &move2048 = youmei<2048>;
SKILL_EFFECT(2048, move2048)
static constexpr auto &move2049 = youmei<2049>;
SKILL_EFFECT(2049, move2049)
