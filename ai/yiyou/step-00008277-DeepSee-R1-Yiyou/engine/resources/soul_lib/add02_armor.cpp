// effect_icon 2533，effect_des 549–553。背包监听只安装一次，登场结算独立执行。见 docs/add-02.md
#include "add02_souls.h"
#include "../add02_marks.h"
namespace {
using namespace a02;
using namespace five;
void mark(C *c, int side, int k) {
    ledger(c, side)[253310 + k] = c->roundCount + 5;
    if (k == Wood)
        c->grant_chance_gate(1 - side, 2533, ChanceTag::AnomalyAttach, 50, 0, -1, kChanceSourceAll, 5,
                             EffectScope::TEAM);
}
// 附上木之伸曲的那一次异常自己也要拦下（effect_des 551）。先问闸门再发事件，所以背包里有帝皇铠甲就常驻一张票，
// 事件照发、印记照挂；帝皇铠甲消逝时改成不改写。
void wood_gate(C *c, int s) {
    c->grant_chance_gate(s, 253310 + Wood, ChanceTag::AnomalyAttach, 50, host(c, s) ? 0 : -1, -1, kChanceSourceAll,
                         0, EffectScope::TEAM);
}
void top_resist(C *c, int s) {
    if (!left(c, s, Rock)) return;
    auto &r = c->getPet(s).resistance;
    int max = 0, top = -1;
    for (int j = 0; j < 6; j++) {
        auto slot = j < 3 ? r.getControlSlot(j) : r.getUncontrolSlot(j - 3);
        if (slot.second > max) {
            max = slot.second;
            top = slot.first;
        } else if (slot.second == max)
            top = -1;
    }
    if (top >= 0)
        c->grant_immunity(s, ImmunityType::ANOMALY, coverage_all(), 1ULL << top, 1, 0, true,
                          EffectScope::ON_STAGE, 0, 2533);
}
R roster(C *c, A a) {
    int s = owner(c, a);
    if (ledger(c, s).count(253301)) return ok;
    ledger(c, s)[253301] = 1;
    sample(c, s);
    wood_gate(c, s);
    c->event_center_.register_watcher(
        EventType::EVENT_VANISH, s, c->roundCount, 0, false,
        [s](C *b, const BattleEvent &e) {
            if (e.target == s) wood_gate(b, s);
        },
        WatcherScope::TEAM);
    c->event_center_.register_watcher(
        EventType::EVENT_PP_REDUCED, s, c->roundCount, 0, false,
        [s](C *b, const BattleEvent &e) {
            if (!host(b, s) || e.target != s || e.slot < 0 || e.slot >= 5 || b->getPet(s).skills[e.slot].pp != 0) return;
            mark(b, s, Metal);
            g_core->pp_restore_points(b, s, e.slot, std::min(5, e.amount));
        },
        WatcherScope::TEAM);
    c->event_center_.register_watcher(
        EventType::EVENT_ANOMALY_ATTACH_LOW_CHANCE, s, c->roundCount, 0, false,
        [s](C *b, const BattleEvent &e) {
            if (e.actor == 1 - s && host(b, s)) mark(b, 1 - s, Wood);
        },
        WatcherScope::TEAM);
    c->register_damage_effect(
        DamagePhase::REDUCE_FLAT, s, DamageEffectCategory::AMP,
        [s](C *b, int) {
            if (b->resolvedDamage.attackerId == s) ledger(b, s)[253350] = b->resolvedDamage.final;
        },
        EffectScope::TEAM);
    c->register_damage_effect(
        DamagePhase::REDUCE_END, s, DamageEffectCategory::AMP,
        [s](C *b, int) {
            auto &d = b->resolvedDamage;
            if (d.attackerId == s && left(b, s, Rock))
                d.final = std::max(d.final, any_int_or(ledger(b, s)[253350]) / 2);
        },
        EffectScope::TEAM);
    c->register_damage_effect(
        DamagePhase::FINAL_CORRECT, s, DamageEffectCategory::AMP,
        [s](C *b, int) {
            auto &d = b->resolvedDamage;
            // 看减伤前那一刻的数：576 一类的免疫会把整段快照连 base 一起清零。
            if (d.attackerId == s && d.isRed && any_int_or(ledger(b, s)[253350]) > 0 && !d.final && host(b, s)) {
                mark(b, s, Rock);
                top_resist(b, s);   // 当场生效，不等下回合开始
            }
        },
        EffectScope::TEAM);
    return ok;
}
R refresh(C *c, A a) {
    int s = owner(c, a);
    sample(c, s);
    top_resist(c, s);
    return ok;
}
R enter(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2533)) return R::kOk;
    int s = owner(c, a), t = 1 - s;
    const int existing = kinds(c);
    mark(c, s, Metal);
    mark(c, t, Wood);
    mark(c, t, Water);
    mark(c, s, Rock);
    //
    const int added = kinds(c) - existing;
    if (!existing || added <= 0) return ok;
    int failed = 0;
    for (int i = 0; i < added; i++) {
        bool success = i == 0   ? g_core->break_round_effects(c, t) == BreakResult::SUCCESS
                       : i == 1 ? g_core->clear_stat_boosts_as(c, t, s) > 0
                                : g_core->dispel_active_anomalies(c, s) > 0;
        if (!success) ++failed;
    }
    // 任一消除成功才追控，抽取不同的异常，未落地的分别补偿。
    int missed = 0;
    if (failed < added) {
        const auto result = g_core->attach_random_anomalies(c, t, {0, 27, 15, 22, 9}, added,
                                                             100, s, ChanceSource::SoulMark);
        missed = added - result.landed;
    }
    if (missed) c->grant_skill_invalid(s, t, c->on_stage[s], 2533, SealKind::SEAL_ALL, 0, missed, false);
    if (failed) g_core->heal_amount(c, s, failed * 100);
    return ok;
}
R after_attack(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2533)) return R::kOk;
    int s = owner(c, a);
    auto &m = c->getPet(s).on_stage_storage;
    int amount = any_int_or(m[252801]);
    auto *k = choice(c, s);
    if (amount > 0 && k && k->type != SkillType::Attribute) {
        m[252801] = 0;
        g_core->deal_pink_damage(c, 1 - s, amount, DamageKind::PERCENT_VALUE, s);
    }
    return ok;
}
R end(C *c, A a) {
    sample(c, owner(c, a));
    return ok;
}
SOUL_PROGRAM(
    2533,
    {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, roster, false, true, SoulScope::ROSTER, true),
     SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, enter, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_ROUND_START, refresh, false, false, SoulScope::ROSTER, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION, after_attack, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION, after_attack, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_OLD_ROUND_END_2, end, false, false, SoulScope::ROSTER, true)})
} // namespace
