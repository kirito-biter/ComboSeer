// https://wiki.biligame.com/seer/精灵:4903
// effect_info / moves 参数，实战依据见 docs/add-06.md
#include "common.h"
#include "../absorb.h"
#include "add09_carrier.h"
#include <primitives/battle_primitives.h>
namespace {
EffectResult sword(BattleContext *c, const EffectArgs &a) {
    auto p = a.int_args;
    int s = p[0], t = p[1];
    int diff = (c->getPet(s).skills[4].pp - c->getPet(t).skills[4].pp) / p[2];
    if (diff > 0) c->ws.preemptive_level[s] += diff;
    std::vector<int> pool(p + 3, p + 9);
    int count = p[9], duration = p[10];
    c->event_center_.register_watcher(
        EventType::EVENT_HIT, s, c->roundCount, 1, false,
        [s, t, pool, count, duration, diff](BattleContext *w, const BattleEvent &e) {
            if (e.actor != s || w->ws.hit_invalid_detected[s])
                return;
            //
            // 一批全部未落地才断回合。部分被免疫不能提前清掉对手的保护。
            auto choices = pool;
            bool any = false;
            for (int j = 0; j < count * diff && !choices.empty(); ++j) {
                int k = choose_skill_range(*w, 2476, j, s, t, 0, int(choices.size()) - 1);
                auto result = g_core->apply_anomaly(w, t, choices[k], duration * diff, s);
                any |= anomaly_triggered(result);
                choices.erase(choices.begin() + k);
            }
            if (!any)
                g_core->break_round_effects(w, t);
        },
        WatcherScope::ON_STAGE, c->watcher_valid_id[s]);
    return EffectResult::kOk;
}
EffectResult absorb(BattleContext *c, const EffectArgs &a) {
    auto p = a.int_args;
    int s = p[0], t = p[1], rounds = 0;
    for (int until : c->abnormal_status_end_round[t])
        rounds += std::max(0, until - int(c->roundCount));
    int n = rounds / p[2] * p[3] * (c->ws.preemptive_level[s] > p[4] ? 2 : 1);
    (void)absorb_hp::take(c, s, t, n, DamageKind::FIXED);
    return EffectResult::kOk;
}
} // namespace
SKILL_EFFECT(2476, sword);
SKILL_EFFECT(2477, absorb);
