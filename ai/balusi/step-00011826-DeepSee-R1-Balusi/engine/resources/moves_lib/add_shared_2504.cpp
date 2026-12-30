// effect_info / moves 参数，实战依据见 docs/add-06.md
#include "common.h"
#include <primitives/battle_primitives.h>
namespace {
// 选择期点亮无视，命中后只在本次在场记账。技能无效不消耗。
EffectResult ignore_positive(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0], t = 1 - s;
    if (c->getPet(s).on_stage_storage.count(2504))
        return EffectResult::kOk;
    // MOVE_RIGHT 两侧固定依次结算。对手尚未结算时挂在其被动桶尾，
    // 等基础先制和条件先制都已入账才判断正负，保留负先制与必先。
    if (t == 0) {
        if (c->ws.preemptive_level[t] > 0)
            c->ws.priority_nullified[t] = true;
    } else {
        auto st = State::BATTLE_FIRST_MOVE_RIGHT;
        Effect e(2504, 0, t, -1, EffectArgs(std::vector<int>{s, t}),
                 [](BattleContext *w, const EffectArgs &b) {
                     int side = b.int_args[1];
                     if (w->ws.preemptive_level[side] > 0)
                         w->ws.priority_nullified[side] = true;
                     return EffectResult::kOk;
                 });
        auto ce = std::make_unique<ContinuousEffect>(e, st, t, -1, c->roundCount);
        ce->once_ = true;
        c->passive_effects.register_effect(st, t, std::move(ce), c->round_effect_valid_id[t]);
    }
    c->event_center_.register_watcher(
        EventType::EVENT_HIT, s, c->roundCount, 1, false,
        [s](BattleContext *w, const BattleEvent &e) {
            if (e.actor == s)
                w->getPet(s).on_stage_storage[2504] = true;
        },
        WatcherScope::ON_STAGE, c->watcher_valid_id[s]);
    return EffectResult::kOk;
}
} // namespace
SKILL_EFFECT(2504, ignore_positive);
