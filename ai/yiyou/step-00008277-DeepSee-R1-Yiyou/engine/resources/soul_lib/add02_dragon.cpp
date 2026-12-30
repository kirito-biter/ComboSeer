#include <primitives/heal_scaling.h>
// effect_icon 2527 / effect_des 536，开战改面板和在场临时上限分账。见 docs/add-02.md
#include "common.h"
#include <effects/add11_anomaly.h>
namespace {
using C = BattleContext;
using A = const EffectArgs &;
using R = EffectResult;
constexpr int record = 252701, temp = 252702, countKey = 252703, best = 252704;
void convert(ElfPet &p, int amount) {
    p.numericalBase.arr[5] += amount;
    // 4921 S1-2、spirits/4921:310–311：对方当前体力与上限一起增加。
    // 自己开战扣上限只截断超出的体力。
    if (amount > 0) p.hp += amount;
    else p.hp = std::min(p.hp, p.numericalBase.arr[5]);
    for (int i = 0; i < 5; ++i) {
        p.numericalProperties.arr[i] = std::max(1, p.numericalProperties.arr[i] - amount);
        p.numericalBase.arr[i] = std::max(1, p.numericalBase.arr[i] - amount);
    }
}
R init(C *c, A a) {
    int s = resolve_owner_from_args(c, a), slot = resolve_subject_slot_from_args(a);
    if (slot < 0) return R::kOk;
    auto &p = c->seerRobot[s].elfPets[slot];
    if (p.soulmark_storage.count(record)) return R::kOk;
    convert(p, -(p.numericalBase.arr[5] / 5));
    p.soulmark_storage[record] = p.numericalBase.arr[5];
    // 有背包节点时引擎不会调用离场钩子，换人完成时用旧槽号撤销临时上限。
    c->event_center_.register_watcher(
        EventType::EVENT_ENTER_STAGE, s, c->roundCount, 0, false,
        [s, slot](C *b, const BattleEvent &e) {
            if (e.actor != s || b->on_stage[s] == slot) return;
            auto &old = b->seerRobot[s].elfPets[slot];
            auto it = old.soulmark_storage.find(temp);
            if (it == old.soulmark_storage.end()) return;
            // 239 消逝已清空整条血槽。536 只撤销尚存的临时上限，
            // 其他削减已触及基础部分时，保留普通精灵的最低 1 点上限。
            if (!b->is_vanished(s, slot))
                old.numericalBase.arr[5] = std::max(1, old.numericalBase.arr[5] - any_int_or(it->second));
            old.hp = std::min(old.hp, old.numericalBase.arr[5]);
            old.soulmark_storage.erase(it);
        },
        WatcherScope::TEAM);
    return R::kOk;
}
R enter(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2527)) return R::kOk;
    init(c, a);
    int s = resolve_owner_from_args(c, a);
    auto &p = c->getPet(s);
    auto &q = c->getPet(1 - s);
    if (q.numericalBase.arr[5] < any_int_or(p.soulmark_storage[record])) {
        convert(q, q.numericalBase.arr[5] / 5);
        // 天堂极龙兽 S1-2，登场压制与抗性槽反制均计入成长。
        auto &count = p.soulmark_storage[countKey];
        count = any_int_or(count) + 1;
    }
    c->event_center_.register_watcher(
        EventType::EVENT_ANOMALY_APPLIED, s, c->roundCount, 0, false,
        [s](C *b, const BattleEvent &e) {
            if (e.target != s) return;
            auto &x = b->getPet(s);
            for (int i = 0; i < 3; i++) {
                auto matches = [&](auto r) { return r.second > 0 && r.first == e.amount; };
                if (!matches(x.resistance.getControlSlot(i)) && !matches(x.resistance.getUncontrolSlot(i)))
                    continue;
                auto &n = x.soulmark_storage[countKey];
                n = any_int_or(n) + 1;
                if (!i)
                    for (int j = 0; j < 5; j++)
                        g_core->pp_restore_slot(b, s, b->on_stage[s], j);
                else
                    b->grant_skill_invalid(s, 1 - s, b->on_stage[s], 2527,
                                           i == 1 ? SealKind::SEAL_ATTRIBUTE : SealKind::SEAL_ATTACK, 0, 1,
                                           true, EffectScope::ON_STAGE, EffectWindowKind::NextRounds);
            }
        },
        WatcherScope::ON_STAGE, c->watcher_valid_id[s], 2527);
    return R::kOk;
}
R restore(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2527)) return R::kOk;
    int s = resolve_owner_from_args(c, a);
    auto &p = c->getPet(s);
    auto &m = p.soulmark_storage;
    if (p.hp <= 0) return R::kOk;
    int &cap = p.numericalBase.arr[5];
    int amount = cap * (1 + std::min(3, any_int_or(m[countKey]))) / 4;
    // S3-1：先按恢复修正判断溢出，再让恢复原语实际入账，避免二次减疗。
    const bool redemption = g_core->has_active_anomaly(c,s,static_cast<int>(AbnormalStatusId::StarRedemption))
        && !add11::active_layer(c,1-s,2511520);
    int effective = c->is_immune(s,ImmunityType::HEAL_BLOCK,c->currentState) ? 0 :
                    scaled_heal_amount(amount, c->heal_mod_pct[s], redemption);
    int excess = effective - (cap - p.hp);
    if (excess > 0) {
        int n = any_int_or(m[temp]), gain = std::min(excess, any_int_or(m[record]) - n);
        cap += gain;
        m[temp] = n + gain;
    } else
        p.on_stage_storage[best] = c->roundCount + 1;
    g_core->heal_amount(c, s, amount);
    return R::kOk;
}
R optimal(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2527)) return R::kOk;
    int s = resolve_owner_from_args(c, a), t = 1 - s;
    if (any_int_or(c->getPet(s).on_stage_storage[best], -1) != c->roundCount) return R::kOk;
    double hi = 0, lo = 100;
    // S3-2，官方 skill_types 52 只拆出圣灵、光及原双系。
    const int choices[][2]={{16,0},{12,0},{16,12}};
    for (const auto& e : choices) {
        hi = std::max<double>(hi, g_core->restraint_multiplier(e, c->getPet(t).elementalAttributes.data()));
        int j = c->roundChoice[t][1];
        if (c->roundChoice[t][0] == 1 && j >= 0 && j < 5)
            lo = std::min<double>(lo, g_core->restraint_multiplier(c->getPet(t).skills[j].element, e));
    }
    c->ws.restraint_view[s] = hi;
    if (lo < 100) c->ws.restraint_view[t] = lo;
    return R::kOk;
}
SOUL_PROGRAM(2527,
             {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, init, false, true, SoulScope::ROSTER, true),
              SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, enter, false, false, SoulScope::STAGE, true),
              SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, optimal, false, false, SoulScope::STAGE, true),
              SoulMarkNodeRef(State::BATTLE_ROUND_END, restore, false, false, SoulScope::STAGE, true)})
} // namespace
