#pragma once
// 2115，DES 212–215。消耗时点见 https://wiki.biligame.com/seer/精灵:4500
#include "add14_common.h"
#include <primitives/battle_primitives.h>
namespace add14::chan {
enum { Red = 4501, Yellow, Blue, White, Entered, Unlocked, Immune, WhiteOn };
enum { Attack = 1, Fixed = 2, Percent = 4, Status = 8, Drop = 16 };
STATE_DISPLAY(4501, "红色龙鳞", "int")
STATE_DISPLAY(4502, "黄色龙鳞", "int")
STATE_DISPLAY(4503, "蓝色龙鳞", "int")
STATE_DISPLAY(4504, "白色龙鳞", "int")
STATE_DISPLAY(4505, "龙鳞已授予", "int")
STATE_DISPLAY(4506, "命定星缘解封", "int")
STATE_DISPLAY(4507, "本回合龙鳞免疫", "int")
inline bool held(const C *c, int s, int color) {
    auto &p = c->seerRobot[s].elfPets[c->on_stage[s]];
    auto &m = color == White ? p.on_stage_storage : p.soulmark_storage;
    auto it = m.find(color);
    return it != m.end() && any_int_or(it->second) > 0;
}
// 白色龙鳞消失时（到期、下场）：消除对手回合类效果、能力提升、护盾、护罩。
inline void fade(C *c, int s) {
    const int t = 1 - s;
    g_core->break_round_effects(c, t);
    g_core->clear_stat_boosts_as(c, t, s);
    c->getPet(t).shield_bank_.clear();
    c->getPet(t).hood_bank_.clear();
}
inline void record(C *c, int s, int flag) { put(c, s, Immune, read(c, s, Immune) | flag); }
inline R enter(C *c, A a) {
    int s = a.int_args[0];
    auto &m = c->getPet(s).soulmark_storage;
    if (!m.count(Entered)) {
        m[Entered] = m[Red] = m[Yellow] = m[Blue] = 1;
        // 换下时在场存储先清空，用跟着精灵走的 WhiteOn 认出「带着白鳞下场」。阵亡不算下场。
        c->event_center_.register_watcher(
            EventType::EVENT_ENTER_STAGE, s, c->roundCount, 0, false,
            [s, slot = c->on_stage[s]](C *b, const BattleEvent &e) {
                auto &pet = b->seerRobot[s].elfPets[slot];
                if (e.actor == s && b->on_stage[s] != slot && pet.soulmark_storage.erase(WhiteOn) && pet.hp > 0)
                    fade(b, s);
            },
            WatcherScope::TEAM);
    }
    for (auto type :
         {ImmunityType::DAMAGE, ImmunityType::PINK_DAMAGE, ImmunityType::ANOMALY, ImmunityType::STAT_DROP}) {
        int color = type == ImmunityType::ANOMALY ? Yellow : type == ImmunityType::STAT_DROP ? Blue : Red;
        ImmunityRoll onDrop;
        if (color == Blue)
            onDrop = [s](C *b, int) {
                record(b, s, Drop);
                return true;
            };
        c->grant_immunity(
            s, type, coverage_all(), 0, 0, 0, true, EffectScope::ON_STAGE, 0, 2115, ImmunityTier::Ancient,
            [s, color](const C *b, int) { return held(b, s, color) || held(b, s, White); }, onDrop);
    }
    watch(c, s, EventType::EVENT_ANOMALY_IMMUNED, [s](C *b, const BattleEvent &e) {
        if (e.target == s && (held(b, s, Yellow) || held(b, s, White)))
            record(b, s, Status);
    });
    watch(c, s, EventType::EVENT_DAMAGE_IMMUNED, [s](C *b, const BattleEvent &e) {
        if (e.target == s && (held(b, s, Red) || held(b, s, White)))
            record(b, s,
                   e.damage_kind == int(DamageKind::NORMAL)  ? Attack
                   : e.damage_kind == int(DamageKind::FIXED) ? Fixed
                                                             : Percent);
    });
    return ok;
}
inline R dragon(C *c, A a) {
    int s = a.int_args[0];
    if (attack(c, s) && c->getPet(s).skills[c->roundChoice[s][1]].element[0] == 15)
        c->ws.force_involve[s] = true;
    return ok;
}
inline R respond(C *c, A a) {
    int s = a.int_args[0], f = read(c, s, Immune);
    if (!held(c, s, White))
        return ok;
    if (f & Attack)
        c->grant_attack_boost(s, 2115, 1, 100, BattleContext::BoostConsumption::AfterDamage, BattleContext::BoostStage::General);
    if (f & Fixed)
        g_core->deal_pink_damage(c, 1 - s, 300, DamageKind::FIXED, s);
    if (f & Percent)
        pink(c, s, resolve_pet_max_hp(c->getPet(s)) * 30 / 100);
    if (f & Status)
        g_core->attach_random_anomalies(c, 1 - s, anomaly_pool_control(), 2, 100, s, ChanceSource::SoulMark);
    if (f & Drop)
        all(c, 1 - s, -2);
    return ok;
}
inline R expire(C *c, A a) {
    int s = a.int_args[0], t = 1 - s, f = read(c, s, Immune);
    put(c, s, Immune, 0);
    if (c->getPet(s).hp <= 0)
        return ok;
    auto &m = c->getPet(s).soulmark_storage;
    int n = read(c, s, White);
    if (n > 0)
        put(c, s, White, n - 1);
    if (n == 1) {
        m.erase(WhiteOn);
        fade(c, s);
    }
    bool red = (f & 7) && held(c, s, Red), yellow = (f & Status) && held(c, s, Yellow),
         blue = (f & Drop) && held(c, s, Blue);
    if (red)
        m.erase(Red);
    if (yellow)
        m.erase(Yellow);
    if (blue)
        m.erase(Blue);
    if (red)
        g_core->break_round_effects(c, t);
    if (yellow)
        g_core->clear_stat_boosts_as(c, t, s);
    if (blue) {
        c->getPet(t).shield_bank_.clear();
        c->getPet(t).hood_bank_.clear();
    }
    if (!m.count(Unlocked) && !held(c, s, Red) && !held(c, s, Yellow) && !held(c, s, Blue)) {
        m[Unlocked] = 1;
        put(c, s, White, 3);
        m[WhiteOn] = 1;
        for (auto &skill : c->getPet(s).skills)
            if (skill.id == 28328)
                skill.is_locked = false;
    }
    return ok;
}
} // namespace add14::chan
