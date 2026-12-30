#pragma once
#include "common.h"
#include "../absorb.h"
namespace add06 {
using C = BattleContext;
using A = const EffectArgs &;
using R = EffectResult;
constexpr R ok = R::kOk;
inline bool used(C *c, int s) {
    return c->skill_use_seq[s] > c->ws.skill_use_seq_round_start[s];
}
inline bool attack(C *c, int s) {
    return used(c, s) && c->ws.skill_type_view[s] != int(SkillType::Attribute);
}
inline int hpmax(C *c, int s) {
    return resolve_pet_max_hp(c->getPet(s));
}
// effect_des 323 按比例吸取走百分比粉伤。
inline void siphon(C *c, int s, int amount) {
    absorb_hp::take(c, s, 1 - s, amount, DamageKind::PERCENT_VALUE);
}
template <class T> T &data(C *c, int s, int k, bool persistent = false) {
    auto &p = c->getPet(s);
    auto &v = (persistent ? p.soulmark_storage : p.on_stage_storage)[k];
    if (!v.has_value())
        v = T{};
    return std::any_cast<T &>(v);
}
template <class F> void watch(C *c, int s, EventType t, F f) {
    c->event_center_.register_watcher(t, s, c->roundCount, 0, false, f, WatcherScope::ON_STAGE,
                                      c->watcher_valid_id[s]);
}
} // namespace add06
