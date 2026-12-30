// effect_icon 2291/2344，effect_des 342–351，场景11702。监听按宿主槽位绑定。
// 共用后备支援程序，晨星增减与触发上限均由同一只宿主的层数控制。
#include "common.h"
#include "add02_water.h"
#include "../add17_common.h"
namespace {
using namespace a17;
constexpr int star = 229100, solo = 229101, armed = 229102, lastShield = 229103, fade = 229104,
              kill = 229105;
int stars(ElfPet &p) { return any_int_or(p.soulmark_storage[star]); }
bool upgraded(ElfPet &p) { return p.soulMark.id == 2344; }
int support(BattleContext *c, int s, int slot, bool repeat = true) {
    auto &p = c->seerRobot[s].elfPets[slot];
    auto &mem = p.soulmark_storage;
    if (p.hp <= 0 || stars(p) >= (upgraded(p) ? 5 : 4) ||
        (c->on_stage[s] == slot && !any_int_or(mem[solo])))
        return 0;
    // DES 342 的支援由后备指定在场者。薇尔诗禁指定，水印在指定时拦截；
    // 未支援不加晨星、不扣翻倍。唯一存活的在场自援不受这两个场域限制。
    if (c->on_stage[s] != slot && (c->block_offstage_to_onstage || add02_water_blocks(c, s, s)))
        return 0;
    mem[star] = stars(p) + 1;
    int n = any_int_or(mem[223600]);
    if (repeat && n > 0) {
        mem[223600] = n - 1;
        return 2;
    }
    return 1;
}
EffectResult entry(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a);
    auto &p = c->getPet(s);
    if (any_int_or(p.soulmark_storage[solo]))
        return ok;
    for (int i = 0; i < 6; ++i)
        if (i != c->on_stage[s] && c->seerRobot[s].elfPets[i].hp > 0)
            return ok;
    p.soulmark_storage[solo] = 1;
    g_core->heal_amount(c, s, resolve_pet_max_hp(p));
    for (int i = 0; i < 5; ++i)
        g_core->pp_restore_slot(c, s, c->on_stage[s], i);
    auto &skill = p.skills[4];
    skill.type = SkillType::Special;
    for (int i = 0; i < 2; ++i)
        skill.element[i] = p.elementalAttributes[i];
    if (upgraded(p))
        skill.power = 160;
    return ok;
}
template <int id> EffectResult setup(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a), slot = c->find_pet_with_soulmark(s, id);
    if (slot < 0)
        return ok;
    auto &mem = c->seerRobot[s].elfPets[slot].soulmark_storage;
    if (any_int_or(mem[armed]))
        return ok;
    mem[armed] = 1;
    c->grant_immunity(s, ImmunityType::INSTANT_KILL, coverage_all(), 0, 0, 0, false, EffectScope::TEAM,
                      1, id, ImmunityTier::Modern, [s, slot](const BattleContext *b, int) {
                          return b->seerRobot[s].elfPets[slot].hp > 0;
                      });
    auto listen = [&](EventType type, auto fn) {
        c->event_center_.register_watcher(type, s, c->roundCount, 0, false, fn, WatcherScope::TEAM, 0,
                                          id, BattleCallbackCopy::Audited);
    };
    listen(EventType::EVENT_HP_TO_ZERO, [=](BattleContext *b, const BattleEvent &e) {
        auto &p = b->seerRobot[s].elfPets[slot];
        if (e.target != s || !e.blocked || p.hp <= 0 || any_int_or(p.soulmark_storage[kill]))
            return;
        p.soulmark_storage[kill] = 1;
        immune(b, s, 2, id, EffectScope::ON_STAGE);
    });
    // 无效技能专用出口负责重算，保底走红伤管线，护盾、挡伤仍参与。
    // 现有2269只为38275监听。遗颂首次出招即无效也要补偿，不能在命中后才武装。
    listen(EventType::EVENT_SKILL_INVALID, [=](BattleContext *b, const BattleEvent &e) {
        if (e.actor != s || b->on_stage[s] != slot || b->roundChoice[s][0] != 1)
            return;
        int index = b->roundChoice[s][1];
        if (index < 0 || index >= 5 || b->getPet(s).skills[index].id != 37834)
            return;
        g_core->break_round_effects(b, 1 - s);
        g_core->seal_skill(b, s, 1 - s, 2269, false, true, 1, 0, true, -1, EffectScope::ON_STAGE, false,
                           100, false);
    });
    c->invalid_skill_damage_hooks.push_back([=](BattleContext *b, int actor) {
        if (actor != s)
            return false;
        int k = support(b, s, slot);
        if (!k)
            return false;
        // 词条433、343/347，时点一览 L127、206。无效先取消原伤，
        // 只让支援保底参与后续结算，不把原招威力再算一遍。
        b->ws.skill_power_view[s].materialize(0);
        int &floor = b->ws.damage_floor[s];
        floor = std::max(floor, k * (id == 2344 ? 350 : 300));
        return true;
    });
    listen(EventType::EVENT_ANOMALY_APPLIED, [=](BattleContext *b, const BattleEvent &e) {
        auto &store = b->seerRobot[s].elfPets[slot].soulmark_storage;
        if (e.target != s || any_int_or(store[lastShield], -1) == b->roundCount)
            return;
        int n = support(b, s, slot) * (id == 2344 ? 140 : 100);
        if (!n)
            return;
        store[lastShield] = b->roundCount;
        auto &p = b->getPet(s);
        p.shield_bank_.add(ShieldBank::kSoulShieldPriority, n, id, 0);
        p.hood_bank_.add(ShieldBank::kSoulShieldPriority, n, id, 0);
    });
    listen(EventType::EVENT_OPPONENT_DEFEATED, [=](BattleContext *b, const BattleEvent &e) {
        if (e.actor == s && e.target != s && b->getPet(s).hp > 0) {
            int k = support(b, s, slot);
            if (k)
                g_core->heal_amount(b, s,
                                    resolve_pet_max_hp(b->getPet(s)) * k * (id == 2344 ? 35 : 30) / 100);
        }
        if (e.target == s && e.actor == 1 - s && e.slot == b->on_stage[s] &&
            support(b, s, slot, false)) {
            g_core->break_round_effects(b, 1 - s);
            int i = choose_soul_range(*b, id, 1, s, 1 - s, 0, 4);
            g_core->pp_zero_slot(b, 1 - s, i, s);
        }
    });
    c->register_damage_effect(
        DamagePhase::AMP, s, DamageEffectCategory::AMP,
        [=](BattleContext *b, int) {
            auto &d = b->resolvedDamage;
            if (d.attackerId != s)
                return;
            int bonus = b->on_stage[s] == slot ? 10 * stars(b->getPet(s)) : 0;
            if (id == 2344 && d.isCrit)
                bonus += 35 * support(b, s, slot);
            d.addPct += bonus;
            d.final = d.final * (100 + bonus) / 100;
        },
        EffectScope::TEAM, BattleCallbackCopy::Audited);
    c->register_damage_effect(
        DamagePhase::REDUCE_PCT, s, DamageEffectCategory::MITIGATE,
        [=](BattleContext *b, int) {
            auto &d = b->resolvedDamage;
            if (d.defenderId == s && b->on_stage[s] == slot)
                d.reduce_general(10 * stars(b->getPet(s)));
        },
        EffectScope::TEAM, BattleCallbackCopy::Audited);
    c->register_pink_damage_effect(
        PinkDamagePhase::AMP, s,
        [=](BattleContext *b, int) {
            if (b->on_stage[s] != slot)
                return;
            auto &d = b->resolvedPink;
            int factor = (d.actor == s) - (d.target == s);
            d.final = d.final * (100 + factor * 10 * stars(b->getPet(s))) / 100;
        },
        EffectScope::TEAM, BattleCallbackCopy::Audited);
    uint64_t mask = 0;
    for (int i : anomaly_pool_control())
        mask |= 1ULL << i;
    c->grant_immunity(s, ImmunityType::ANOMALY, coverage_all(), mask, 0, 0, true, EffectScope::TEAM, 0,
                      id + 10000, ImmunityTier::Modern, [=](const BattleContext *b, int) {
                          auto &st = b->seerRobot[s].elfPets[slot].soulmark_storage;
                          auto it = st.find(star);
                          return b->on_stage[s] == slot && it != st.end() && any_int_or(it->second) > 0;
                      });
    return ok;
}
template <int id> EffectResult reduce(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a), i = c->find_pet_with_soulmark(s, id);
    //
    // 351 命运晨星在登场后才递减，两个版本用同一词条。
    if (i < 0 || c->on_stage[s] != i)
        return ok;
    auto &p = c->seerRobot[s].elfPets[i];
    auto &mem = p.soulmark_storage;
    if (stars(p) && any_int_or(mem[fade], -1) != c->roundCount) {
        mem[star] = stars(p) - 1;
        mem[fade] = c->roundCount;
    }
    return ok;
}
EffectResult dawn(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a), i = c->find_pet_with_soulmark(s, 2344);
    if (i < 0)
        return ok;
    auto &p = c->seerRobot[s].elfPets[i];
    if (any_int_or(p.soulmark_storage[fade], -1) != c->roundCount || !stars(p))
        return ok;
    if (i == c->on_stage[s])
        g_core->heal_amount(c, s, 100 * stars(p));
    else
        p.hp = std::min(resolve_pet_max_hp(p), p.hp + 100 * stars(p));
    return ok;
}
} // namespace
SOUL_PROGRAM(2291, {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &setup<2291>, false, false,
                                    SoulScope::ROSTER, true),
                    SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &entry, false, false,
                                    SoulScope::STAGE, true),
                    SoulMarkNodeRef(State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END, &reduce<2291>, false,
                                    false, SoulScope::ROSTER, true)});
SOUL_PROGRAM(2344, {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &setup<2344>, false, false,
                                    SoulScope::ROSTER, true),
                    SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &entry, false, false,
                                    SoulScope::STAGE, true),
                    SoulMarkNodeRef(State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END, &reduce<2344>, false,
                                    false, SoulScope::ROSTER, true),
                    SoulMarkNodeRef(State::BATTLE_OLD_ROUND_END_2, &dawn, false, false,
                                    SoulScope::ROSTER, true)});
