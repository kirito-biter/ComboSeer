// effect_icon 2298，先制时快照满 PP，用技、命中分别触发。见 docs/add-02.md
#include "add02_souls.h"
namespace {
using namespace a02;
constexpr int full = 229801, quick = 229802, extra = 229803;
R arm(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2298)) return R::kOk;
    int s = owner(c, a);
    watch(c, s, 2298, EventType::EVENT_HIT, [s](C *b, const BattleEvent &e) {
        if (e.actor != s || !onstage_has_soul_mark(b, s, 2298)) return;
        auto *k = choice(b, s);
        if (!k) return;
        int t = 1 - s;
        if (any_int_or(b->getPet(s).on_stage_storage[full]) && g_core->dispel_active_anomalies(b, t) > 0)
            apply(b, s, 8);
        else {
            bool attr = k->type == SkillType::Attribute;
            const auto &row = b->getPet(s).soulMark.args.owned_int_args;
            g_core->apply_anomaly_checked(b, t, attr ? 29 : 20, random_anomaly_duration(), s,
                                          row.at(attr ? 1 : 0), ChanceSource::SoulMark);
        }
    });
    watch(c, s, 2298, EventType::EVENT_SKILL_USED, [s](C *b, const BattleEvent &e) {
        if (e.actor == s && onstage_has_soul_mark(b, s, 2298) &&
            any_int_or(b->getPet(s).on_stage_storage[extra], -1) == b->roundCount)
            g_core->deal_pink_damage(b, 1 - s, b->getPet(s).soulMark.args.owned_int_args.at(2),
                                     DamageKind::FIXED, s);
    });
    return ok;
}
R plan(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2298)) return R::kOk;
    int s = owner(c, a);
    auto &m = c->getPet(s).on_stage_storage;
    if (auto *k = choice(c, s)) {
        m[full] = int(k->pp == k->maxPP);
        if (any_int_or(m[quick], -1) == c->roundCount)
            c->ws.preemptive_level[s] += c->getPet(s).soulMark.args.owned_int_args.at(3);
    }
    return ok;
}
R end_round(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2298)) return R::kOk;
    int s = owner(c, a);
    auto &p = c->getPet(s);
    if (p.hp <= 0) return ok;
    g_core->heal_amount(c, s, p.soulMark.args.owned_int_args.at(2));
    if (p.hp * 2 != p.numericalBase.arr[5])
        p.on_stage_storage[p.hp * 2 < p.numericalBase.arr[5] ? quick : extra] = c->roundCount + 1;
    return ok;
}
SOUL_PROGRAM(2298,
             {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, arm, false, false, SoulScope::STAGE, true),
              SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, plan, false, false, SoulScope::STAGE, true),
              SoulMarkNodeRef(State::BATTLE_OLD_ROUND_END_2, end_round, false, false, SoulScope::STAGE,
                              true)})
} // namespace
