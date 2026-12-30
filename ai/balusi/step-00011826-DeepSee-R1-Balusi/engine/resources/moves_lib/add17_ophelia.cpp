// 2203、2235、2236、2238、2270、2272。实战11702，选择期只监听本招的无效事件。
#include "limited_skill.h"
#include "../add17_common.h"
namespace {
using namespace a17;
EffectResult invalidArmor(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0];
    limited_skill::watch(c, s, 2203, EventType::EVENT_SKILL_INVALID, WatcherScope::ON_STAGE, 1,
                         [s](BattleContext *b, const BattleEvent &e) {
                             if (e.actor != s)
                                 return false;
                             g_core->seal_skill(b, s, 1 - s, 2203, false, true, 1, 0, true, -1,
                                                EffectScope::ON_STAGE, false, 100, false);
                             return true;
                         });
    return ok;
}
EffectResult armor(BattleContext *c, const EffectArgs &a) {
    auto v = a.int_args;
    int s = v[0], pct = v[3], id = v[4];
    int key = g_core->seal_skill(c, s, 1 - s, 2270, false, true, v[2], 0, true, -1,
                                 EffectScope::ON_STAGE, false, 100, false);
    limited_skill::watch(c, s, 2270, EventType::EVENT_SKILL_ARMOR_RESOLVED, WatcherScope::ON_STAGE, 0,
                         [=](BattleContext *b, const BattleEvent &e) {
                             // 术语三：被穿时保留次数，后续成功免疫才结算附加异常。
                             if (e.actor != s || e.grant_id != key || !e.blocked)
                                 return false;
                             status(b, s, id, ChanceSource::Skill, pct);
                             return true;
                         });
    return ok;
}
EffectResult onBreak(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0], n = a.int_args[3], r = a.int_args[2];
    int start = c->round_effect_start_round(s, r);
    limited_skill::watch(c, s, 2238, EventType::EVENT_BREAK, WatcherScope::ON_STAGE,
                         start + r - c->roundCount, [=](BattleContext *b, const BattleEvent &e) {
                             if (e.target != s || b->roundCount < start)
                                 return false;
                             immune(b, s, n, 2238, EffectScope::ON_STAGE);
                             return true;
                         });
    return ok;
}
EffectResult starBoost(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0], n = any_int_or(c->getPet(s).soulmark_storage[229100]) ? 2 : 1;
    for (int i = 0; i < 6; ++i)
        g_core->stat_change(c, s, i, n);
    return ok;
}
EffectResult doubles(BattleContext *c, const EffectArgs &a) {
    c->getPet(a.int_args[0]).soulmark_storage[223600] = a.int_args[2];
    return ok;
}
EffectResult otherAlive(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0];
    for (int i = 0; i < 6; ++i)
        if (i != c->on_stage[s] && c->seerRobot[s].elfPets[i].hp > 0) {
            c->ws.damage_add_pct[s] += a.int_args[2];
            break;
        }
    return ok;
}
} // namespace
SKILL_EFFECT(2203, invalidArmor)
SKILL_EFFECT(2235, starBoost)
SKILL_EFFECT(2236, doubles)
SKILL_EFFECT(2238, onBreak)
SKILL_EFFECT(2270, armor)
SKILL_EFFECT(2272, otherAlive)
