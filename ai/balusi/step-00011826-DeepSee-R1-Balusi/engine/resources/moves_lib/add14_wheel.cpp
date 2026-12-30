// effect_info 166 对方使用时响应，421 击败时吸强。docs/add-14.md
#include "common.h"
#include "official_levels.h"
namespace {
using C = BattleContext;
using A = const EffectArgs &;
using R = EffectResult;
R respond(C *c, A a) {
    auto p = a.int_args;
    int s = p[0], t = p[1];
    if (c->roundCount >= p[5] && executed_skill_this_round(c, t) && !executed_skill_is_attack(c, t) &&
        roll_skill_gate(*c, 166, 1, s, t, p[3], 100)) {
        if (p[4] < 0)
            g_core->stat_drop(c, t, official_levels::slot[p[2]], -p[4], s);
        else
            g_core->stat_change(c, t, official_levels::slot[p[2]], p[4]);
    }
    return R::kOk;
}
R lost(C *c, A a) {
    auto p = a.int_args;
    register_round_effect(c, State::BATTLE_ROUND_END, p[0], 166, p[2],
                          {p[0], p[1], p[3], p[4], p[5], c->round_effect_start_round(p[0], p[2])}, respond);
    return R::kOk;
}
R cycle(C *c, A a) {
    int s = a.int_args[0];
    c->event_center_.register_watcher(
        EventType::EVENT_OPPONENT_DEFEATED, s, c->roundCount, 1, true,
        [s](C *b, const BattleEvent &e) {
            if (e.actor == s && e.target == 1 - s)
                g_core->transfer_stat_boosts(b, 1 - s, s);
        },
        WatcherScope::ON_STAGE, c->watcher_valid_id[s], 421);
    return R::kOk;
}
SKILL_EFFECT(166, lost);
SKILL_EFFECT(421, cycle);
} // namespace
