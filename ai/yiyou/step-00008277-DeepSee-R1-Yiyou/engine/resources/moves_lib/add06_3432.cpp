// https://wiki.biligame.com/seer/精灵:3432
// effect_info / moves 参数，实战依据见 docs/add-06.md
#include "foe_bound.h"
#include "common.h"
#include "../absorb.h"
#include <primitives/add02_skill_heal.h>
#include <primitives/battle_primitives.h>
namespace {
#include "../add06_moon.h"
EffectResult moon(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0], n = moon06::left(c, 1 - s);
    // add-13 的血月、寒月按阵营编号加一登记。单独部署时不凭空造月。
    for (int key : {41470531, 41470532}) {
        auto it = c->plugin_storage.find(key);
        if (it != c->plugin_storage.end() && any_int_or(it->second) == 2 - s)
            it->second = s + 1;
    }
    moon06::give(c, 1 - s, -n);
    moon06::give(c, s, n);
    return EffectResult::kOk;
}
EffectResult fog(BattleContext *c, const EffectArgs &a) {
    auto p = a.int_args;
    int s = p[0], t = p[1];
    bool mine = g_core->reduce_active_anomaly_rounds(c, s, p[2]) > 0;
    bool foe = g_core->reduce_active_anomaly_rounds(c, t, p[2]) > 0;
    if (mine && roll_skill_percent(*c, 2579, 0, s, t, p[3]))
        g_core->apply_anomaly(c, t, p[4], random_anomaly_duration(), s);
    if (foe && roll_skill_percent(*c, 2579, 1, s, t, p[5]))
        g_core->apply_anomaly(c, t, p[6], random_anomaly_duration(), s);
    if (!mine && !foe)
        moon06::give(c, t, 1 + moon06::mirrors(c, s));
    return EffectResult::kOk;
}
EffectResult freeze(BattleContext *c, const EffectArgs &a) {
    auto p = a.int_args;
    for (int i = 0; i < 6; ++i)
        if (c->ability_level(p[1], i) > 0) {
            g_core->break_round_effects(c, p[1]);
            if (roll_skill_percent(*c, 2001, 0, p[0], p[1], p[2]))
                g_core->apply_anomaly(c, p[1], p[3], p[4], p[0]);
            break;
        }
    return EffectResult::kOk;
}
EffectResult winter(BattleContext *c, const EffectArgs &a) {
    auto p = a.int_args;
    int s = p[0], id = p[3], hp = p[4];
    if (g_core->has_active_anomaly(c, p[1], p[2])) {
        // 冰封会衍化为冻伤，通用 EXPIRED 只发送无衍化状态。
        // 在面板剩余一轮的扣减点检查，免得等到下轮转化后才处理。
        int start = c->round_effect_start_round(s, 5, EffectWindowKind::InRounds);
        foe_bound::round(c, s, State::BATTLE_ROUND_REDUCTION_ALL_ROUND_MINUS, 2577, 5, start,
                              {s, id, hp, start}, [](BattleContext *w, const EffectArgs &args) {
                                  const auto *q = args.int_args;
                                  if (w->roundCount < q[3])
                                      return EffectResult::kOk;
                                  for (int side : {0, 1}) {
                                      int end = w->abnormal_status_end_round[side][q[1]];
                                      if (end > 0 && end <= w->roundCount + 1 &&
                                          !w->anomaly_rounds_frozen[side] && q[2] == 0 &&
                                          w->getPet(side).hp > 0)
                                          g_core->force_hp_to_zero(w, side, q[0]);
                                  }
                                  return EffectResult::kOk;
                              });
    }
    return EffectResult::kOk;
}
//
// 没有红伤事件（例如全被护盾吸收）时仍在行动后结算一次。
constexpr int pending_drain = 2590001;
void settle_drain(BattleContext *c, int s, int base, int step) {
    if (!c->getPet(s).on_stage_storage.erase(pending_drain)) return;
    const int pct = base + step * moon06::mirrors(c, s);
    skill_heal::Scope source(c, s);
    absorb_hp::take(c, s, 1 - s, max_hp_of(c, 1 - s) * pct / 100, DamageKind::PERCENT_VALUE);
}
EffectResult after_drain(BattleContext *c, const EffectArgs &a) {
    const auto *p = a.int_args;
    c->event_center_.remove_watcher(p[3]);
    settle_drain(c, p[0], p[1], p[2]);
    return EffectResult::kOk;
}
EffectResult drain(BattleContext *c, const EffectArgs &a) {
    const auto *p = a.int_args;
    const int s = p[0], pct = p[2] + p[3] * moon06::mirrors(c, s);
    c->getPet(s).on_stage_storage[pending_drain] = true;
    const int id = c->event_center_.register_watcher(
        EventType::EVENT_TAKE_DAMAGE, s, c->roundCount, 1, false,
        [s, base = p[2], step = p[3]](BattleContext *b, const BattleEvent &hit) {
            if (hit.actor == s && hit.target == 1 - s && hit.damage_kind == int(DamageKind::NORMAL))
                settle_drain(b, s, base, step);
        }, WatcherScope::ON_STAGE, c->watcher_valid_id[s], 2590, BattleCallbackCopy::Audited);
    const State st = c->is_second_mover(s) ? State::BATTLE_SECOND_AFTER_ACTION : State::BATTLE_FIRST_AFTER_ACTION;
    Effect e(2590, 0, s, 0, EffectArgs(std::vector<int>{s, p[2], p[3], id}), after_drain);
    c->register_skill_effect(st, s, std::make_unique<ContinuousEffect>(e, st, s, 1, c->roundCount));
    return effect_set_damage_amp_extra(c, EffectArgs(std::vector<int>{s, p[1], pct}));
}
} // namespace
SKILL_EFFECT(2001, freeze);
SKILL_EFFECT(2577, winter);
SKILL_EFFECT(2578, moon);
SKILL_EFFECT(2579, fog);
SKILL_EFFECT(2590, drain);
