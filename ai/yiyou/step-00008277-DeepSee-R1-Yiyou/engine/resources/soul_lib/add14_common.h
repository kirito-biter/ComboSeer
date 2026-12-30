#pragma once
#include "common.h"
namespace add14 {
using C = BattleContext;
using A = const EffectArgs &;
using R = EffectResult;
constexpr R ok = R::kOk;
inline int read(C *c, int s, int key) {
    auto &m = c->getPet(s).on_stage_storage;
    auto i = m.find(key);
    return i == m.end() ? 0 : any_int_or(i->second);
}
inline void put(C *c, int s, int key, int v) {
    auto &m = c->getPet(s).on_stage_storage;
    if (v)
        m[key] = v;
    else
        m.erase(key);
}
inline bool attack(C *c, int s) {
    int i = c->roundChoice[s][1];
    return c->roundChoice[s][0] == 1 && i >= 0 && i < 5 &&
           c->getPet(s).skills[i].type != SkillType::Attribute;
}
inline bool boosted(C *c, int s) {
    for (int i = 0; i < 6; ++i)
        if (c->ability_levels[s][i] > 0)
            return true;
    return false;
}
inline void all(C *c, int s, int d) {
    for (int i = 0; i < 6; ++i) {
        if (d > 0)
            g_core->stat_change(c, s, i, d);
        else
            g_core->stat_drop(c, s, i, -d, 1 - s);
    }
}
inline int restore_hp14(C *c, int s, int n) {
    auto &p = c->getPet(s);
    int hp = p.hp;
    if (hp > 0)
        g_core->heal_amount(c, s, n);
    return p.hp - hp;
}
inline void pink(C *c, int s, int n) {
    if (n > 0)
        g_core->deal_pink_damage(c, 1 - s, n, DamageKind::PERCENT_VALUE, s);
}
inline void seal(C *c, int s, int id, bool attr, bool atk, int turns, bool hit = false) {
    g_core->seal_skill(c, s, 1 - s, id, attr, atk, 0, turns, true, -1, EffectScope::ON_STAGE, hit, 100,
                       false);
}
inline int zero(C *c, int s, int id) {
    int slots[5], n = 0;
    for (int i = 0; i < 5; ++i)
        if (c->getPet(1 - s).skills[i].pp > 0)
            slots[n++] = i;
    if (!n)
        return -1;
    int i = slots[choose_soul_range(*c, id, 1, s, 1 - s, 0, n - 1)];
    g_core->pp_zero_slot(c, 1 - s, i, s);
    return i;
}
template <class F> void watch(C *c, int s, EventType type, F f) {
    c->event_center_.register_watcher(type, s, c->roundCount, 0, false, f, WatcherScope::ON_STAGE,
                                      c->watcher_valid_id[s]);
}
} // namespace add14
#define ADD14_NODE(st, fn) SoulMarkNodeRef(State::st, &fn, false, false, SoulScope::STAGE, true)
