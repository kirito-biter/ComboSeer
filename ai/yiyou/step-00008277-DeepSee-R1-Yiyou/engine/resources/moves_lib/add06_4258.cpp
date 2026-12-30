// https://wiki.biligame.com/seer/精灵:4258
// effect_info / moves 参数，实战依据见 docs/add-06.md
#include "common.h"
#include <primitives/battle_primitives.h>
namespace {
bool free_trigger(BattleContext *c, int s) {
    if (any_int_or(c->getPet(s).on_stage_storage[254556], -1) != c->roundCount)
        return false;
    for (const auto &ticket : c->rule_center_.entries()) {
        if (ticket.target == s && ticket.category == RuleCategory::IMMUNE &&
            ticket.source_effect_id >= 254500 && ticket.source_effect_id < 254556 &&
            !c->rule_center_.is_expired(ticket, c->roundCount))
            return true;
    }
    return false;
}
EffectResult equalize(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0], t = 1 - s;
    bool weak = false;
    // 2565“获得等同于自身能力下降的能力提升”，负一级只补一级。
    for (int i = 0; i < 6; ++i) {
        const int level = c->ability_level(s, i);
        if (level < 0) {
            weak = true;
            g_core->stat_change(c, s, i, -level);
        }
    }
    if (!weak || free_trigger(c, s))
        g_core->break_round_effects(c, t);
    return EffectResult::kOk;
}
EffectResult finish_zero(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0], t = 1 - s;
    int n = max_hp_of(c, t) / 3;
    g_core->deal_pink_damage(c, t, n, DamageKind::PERCENT_VALUE, s);
    int after = c->getPet(t).hp;
    if (after > 0 || free_trigger(c, s))
        g_core->heal_amount(c, s, n); // 继承 1709，未击败回名义量。
    return EffectResult::kOk;
}
EffectResult inherit_zero(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0], t = 1 - s;
    bool both = free_trigger(c, s);
    c->ws.boost_pierced[t] = true;
    if (both || !c->is_second_mover(s)) {
        c->grant_immunity(s, ImmunityType::ANOMALY, coverage_all(), 0, 2, 1295, false,
                          EffectScope::ON_STAGE, 0, 1295);
        c->rule_center_.grant_reflect(s, -1, 1295, s, 2);
    }
    if (both || c->is_second_mover(s)) {
        c->ws.damage_add_pct[s] += 100;
        if (both || c->getPet(t).hp > c->getPet(s).hp)
            // 环·源篇 M1-2 与《术语一览·九》：同句追加，通用增伤合计 150%。
            c->ws.damage_add_pct[s] += 50;
    }
    if (both && !c->has_any_active_abnormal_status(s)) {
        int i = c->executing_skill_slot(s);
        if (i >= 0)
            for (const auto &row : c->getPet(s).skills[i].rawEffectRecords)
                if (row.effect_id == 2240 && row.args.size() == 1)
                    c->ws.skill_power_view[s] =
                        int(c->ws.skill_power_view[s]) * (100 + row.args[0]) / 100;
    }
    State st =
        c->is_second_mover(s) ? State::BATTLE_SECOND_AFTER_ACTION : State::BATTLE_FIRST_AFTER_ACTION;
    Effect e(2566, 0, s, 0, EffectArgs(std::vector<int>{s, t}), finish_zero);
    c->register_skill_effect(st, s, std::make_unique<ContinuousEffect>(e, st, s, 1, c->roundCount));
    return EffectResult::kOk;
}
} // namespace
SKILL_EFFECT(2565, equalize);
SKILL_EFFECT(2566, inherit_zero);
