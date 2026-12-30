// 1368 / 1738 / 1739，命中失效与整招封锁分开。docs/add-14.md
#include "common.h"
#include "../add14_totem.h"
namespace {
using C = BattleContext;
using A = const EffectArgs &;
using R = EffectResult;
R block(C *c, A a) {
    int s = a.int_args[0];
    g_core->seal_skill(c, s, 1 - s, 1368, true, true, 0, 1, true, -1, EffectScope::ON_STAGE, false, 100,
                       false);
    return R::kOk;
}
R steel(C *c, A a) {
    auto p = a.int_args;
    auto &bank = c->getPet(p[1]).shield_bank_;
    if (const int removed = bank.total()) {
        bank.clear();
        // 护盾消失同样触发血色风暴（战之狂热 M3-3），与 1215 一致。
        c->event_center_.emit(BattleEvent{EventType::EVENT_SHIELD_BROKEN, p[0], p[1], removed});
        register_next_rounds_effect(c, State::BATTLE_ROUND_START, p[0], 1368, p[2], {p[0], p[1]}, block);
    }
    return R::kOk;
}
R fate(C *c, A a) {
    auto p = a.int_args;
    int s = p[0], t = p[1];
    bool success = false;
    for (int i : {s, t}) {
        success |= g_core->break_round_effects(c, i) == BreakResult::SUCCESS;
        success |= g_core->clear_stat_boosts_as(c, i, s) > 0;
    }
    if (success)
        g_core->apply_anomaly_checked(c, t, p[3], random_anomaly_duration(), s, p[2], ChanceSource::Skill);
    if (add14::totem(c, s).blessings)
        g_core->seal_skill(c, s, t, 1738, true, false, 0, 1, true, -1, EffectScope::ON_STAGE, false, 100,
                           false);
    return R::kOk;
}
R release(C *c, A a) {
    auto p = a.int_args;
    int s = p[0], t = p[1];
    auto &v = add14::totem(c, s);
    int bits = v.blessings;
    v.blessings = 0;
    v.mask = 0;
    for (int i = 0; i < 2; ++i)
        if (bits & (1 << i)) {
            int n = p[2 + i];
            c->rule_center_.grant_hit_invalid(s, -1, 1739, int(HitInvalidMode::kEffectsOnly), 0, i == 0,
                                              EffectScope::ON_STAGE, c->round_effect_valid_id[s], n,
                                              c->round_effect_start_round(s, n));
        }
    if (bits & 4)
        for (int n = 0; n < p[4]; ++n) {
            std::vector<int> pool;
            for (int i = 0; i < 5; ++i)
                if (c->getPet(t).skills[i].pp > 0)
                    pool.push_back(i);
            if (pool.empty())
                break;
            g_core->pp_zero_slot(c, t, pool[choose_skill_range(*c, 1739, 1, s, t, 0, int(pool.size()) - 1)],
                                 s);
        }
    if (!bits && g_core->break_round_effects(c, t) == BreakResult::SUCCESS)
        g_core->heal_amount(c, s, c->getPet(s).numericalBase[NumericalPropertyIndex::HP] / p[5]);
    return R::kOk;
}
SKILL_EFFECT(1368, steel);
SKILL_EFFECT(1738, fate);
SKILL_EFFECT(1739, release);
} // namespace
