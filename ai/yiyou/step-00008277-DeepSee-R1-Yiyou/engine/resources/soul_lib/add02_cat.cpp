// effect_icon 2425，入场重置递减层，血线在回合开始取样。见 docs/add-02.md
#include "add02_souls.h"
#include "../add02_charm.h"
#include "../absorb.h"
namespace {
using namespace a02;
constexpr int age = 242501, pp = 242502, bonus = 242503, hit = 242504;
R enter(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2425)) return R::kOk;
    int s = owner(c, a);
    c->getPet(s).on_stage_storage[age] = 0;
    watch(c, s, 2425, EventType::EVENT_SKILL_USED, [s](C *b, const BattleEvent &e) {
        if (e.actor != s || e.used_attribute) return;
        if (any_int_or(b->getPet(s).on_stage_storage[age]) < 3 &&
            g_core->break_round_effects(b, 1 - s) == BreakResult::SUCCESS)
            apply(b, s, 16);
    });
    return ok;
}
void leave(C *c, int s) {
    auto &pending = c->pending_skill_replacement[1 - s];
    if (pending.active && pending.source_owner == s) pending = {};
}
SOUL_MARK_HOOKS(2425, nullptr, leave)
R start(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2425)) return R::kOk;
    int s = owner(c, a);
    auto &p = c->getPet(s);
    auto &q = c->getPet(1 - s);
    auto &m = p.on_stage_storage;
    int attrs = 0, attacks = 0;
    for (const auto &k : q.skills) {
        if (k.id <= 0) continue;
        if (k.type == SkillType::Attribute) ++attrs;
        else ++attacks;
    }
    m[pp] = p.hp < q.hp ? 1 + attrs : 0;
    m[bonus] = p.hp > q.hp ? 20 * (1 + attacks) : 0;
    return ok;
}
R priority(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2425)) return R::kOk;
    int s = owner(c, a);
    auto &m = c->getPet(s).on_stage_storage;
    if (auto *k = choice(c, s)) {
        if (k->type == SkillType::Attribute)
            c->ws.preemptive_level[s] += any_int_or(m[pp]) > 0; // 只 +1；对手属性招数只加 PP
        else {
            c->ws.preemptive_level[s] += 3 - any_int_or(m[age]) + (any_int_or(m[bonus]) > 0);
            c->ws.damage_add_pct[s] += any_int_or(m[bonus]);
        }
        if (any_int_or(m[hit], -1) == c->roundCount) c->ws.must_hit_grant[s] = true;
    }
    return ok;
}
R after_attack(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2425)) return R::kOk;
    int s = owner(c, a), t = 1 - s;
    if (!c->ws.skill_used[s] || c->ws.skill_type_view[s] == int(SkillType::Attribute)) return ok;
    int amount =
        c->getPet(t).numericalBase.arr[5] * (5 - any_int_or(c->getPet(s).on_stage_storage[age])) / 10;
    (void)absorb_hp::take(c, s, t, amount, DamageKind::PERCENT_VALUE);
    return ok;
}
R finish(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2425)) return R::kOk;
    int s = owner(c, a);
    auto &p = c->getPet(s);
    auto &m = p.on_stage_storage;
    if (p.hp <= 0) return ok;
    if (any_int_or(m[age]) < 3) {
        m[age] = any_int_or(m[age]) + 1;
        g_core->heal_amount(c, s, 240);
    }
    if (int n = any_int_or(m[pp])) g_core->pp_restore(c, s, n, false);
    if (c->getPet(1 - s).hp > 0 && c->ws.skill_used[s]) {
        if (g_core->has_active_anomaly(c, 1 - s, 16))
            charm02::apply(c, s);
        else
            m[hit] = c->roundCount + 1;
    }
    return ok;
}
SOUL_PROGRAM(
    2425,
    {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, enter, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_ROUND_START, start, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, priority, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION, after_attack, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION, after_attack, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_OLD_ROUND_END_2, finish, false, false, SoulScope::STAGE, true)})
} // namespace
