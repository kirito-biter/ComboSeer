#pragma once
#include "common.h"
namespace a02 {
using C = BattleContext;
using A = const EffectArgs &;
using R = EffectResult;
constexpr R ok = R::kOk;
inline int owner(C *c, A a) { return resolve_owner_from_args(c, a); }
inline Skills *choice(C *c, int s) {
    int j = c->roundChoice[s][1];
    return c->roundChoice[s][0] == 1 && j >= 0 && j < 5 ? &c->getPet(s).skills[j] : nullptr;
}
template <class F> void watch(C *c, int s, int id, EventType ev, F fn) {
    c->event_center_.register_watcher(ev, s, c->roundCount, 0, false, fn, WatcherScope::ON_STAGE,
                                      c->watcher_valid_id[s], id);
}
inline void apply(C *c, int s, int id) {
    g_core->apply_anomaly_checked(c, 1 - s, id, random_anomaly_duration(), s, 100, ChanceSource::SoulMark);
}
} // namespace a02
