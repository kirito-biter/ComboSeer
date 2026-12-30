// effect_icon 2138，场景 11700。诡符按受方槽位保留，切走扣血只听主动切换。
#include "common.h"
#include "../add17_common.h"
namespace {
using namespace a17;
EffectResult enter(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a), t = 1 - s;
    if (!g_core->clear_stat_boosts_as(c, t, s) || !status(c, s, 6, ChanceSource::SoulMark))
        status(c, s, 28, ChanceSource::SoulMark);
    c->getPet(s).on_stage_storage[213801] = c->roundCount;
    auto &flag = c->plugin_storage[213802 + s];
    if (any_int_or(flag))
        return ok;
    flag = 1;
    c->event_center_.register_watcher(
        EventType::EVENT_SWAP, s, c->roundCount, 0, false,
        [s, t](BattleContext *b, const BattleEvent &e) {
            if (e.actor != t)
                return;
            int slot = b->prev_on_stage_slot[t];
            if (slot < 0)
                return;
            int n = signs(b->seerRobot[t].elfPets[slot]);
            if (n)
                g_core->deal_off_field_true_damage(b, t, slot, n * 50, s, 1);
        },
        WatcherScope::TEAM);
    c->register_damage_effect(
        DamagePhase::AMP, s, DamageEffectCategory::AMP,
        [s, t](BattleContext *b, int) {
            auto &d = b->resolvedDamage;
            if (d.attackerId == s && d.isCrit) {
                d.addPct += 15 * signs(b->getPet(t));
                d.final = d.final * (100 + 15 * signs(b->getPet(t))) / 100;
            }
        },
        EffectScope::TEAM);
    return ok;
}
EffectResult start(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a);
    if (!up(c, s))
        for (int &x : c->ws.damage_reduce_add[s])
            if (!x) {
                x = 50;
                break;
            }
    return ok;
}
EffectResult priority(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a), i = c->roundChoice[s][1];
    auto &p = c->getPet(s);
    if (c->roundChoice[s][0] == 1 && i >= 0 && i < 5 && p.skills[i].type != SkillType::Attribute) {
        c->ws.preemptive_level[s] += any_int_or(p.on_stage_storage[204500]);
        p.on_stage_storage.erase(204500);
    }
    return ok;
}
EffectResult endRound(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a);
    auto &p = c->getPet(s);
    if (up(c, s))
        g_core->heal_amount(c, s, resolve_pet_max_hp(p) / 3);
    if (any_int_or(p.on_stage_storage[213801], -1) == c->roundCount && c->roundChoice[1 - s][0] == 0)
        add(c->getPet(1 - s), 1);
    return ok;
}
} // namespace
STATE_DISPLAY(213802, "诡符监听甲", "int")
STATE_DISPLAY(213803, "诡符监听乙", "int")
SOUL_PROGRAM(
    2138,
    {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &enter, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_ROUND_START, &start, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, &priority, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_ROUND_END, &endRound, false, false, SoulScope::STAGE, true)});
