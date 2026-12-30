// https://wiki.biligame.com/seer/精灵:3541
// effect_icon 1133，局面依据见 docs/add-06.md
#include "common.h"
#include "add06_helpers.h"
namespace {
using namespace add06;
struct Demon {
    bool first = true, fear = false, low = false;
};
Demon &demon(C *c, int s) {
    return data<Demon>(c, s, 1133, true);
}
R enter(C *c, A a) {
    int s = resolve_owner_from_args(c, a);
    auto &d = demon(c, s);
    if (d.first) {
        d.first = false;
        c->grant_skill_invalid(s, 1 - s, -1, 1133, SealKind::SEAL_ATTACK, 1, 0, false); // 魔灵王篇 S1-1 不可穿
        d.fear = g_core->break_round_effects(c, 1 - s) == BreakResult::SUCCESS;
    }
    return ok;
}
R begin(C *c, A a) {
    int s = resolve_owner_from_args(c, a);
    auto &d = demon(c, s);
    if (d.fear) {
        g_core->apply_anomaly(c, 1 - s, 6, random_anomaly_duration(), s);
        d.fear = false;
    }
    d.low = 2 * c->getPet(s).hp < hpmax(c, s);
    if (2 * c->getPet(s).hp > hpmax(c, s))
        c->grant_immunity(s, ImmunityType::BREAK, coverage_all(), 0, 1, 1133, false,
                          EffectScope::ON_STAGE, 0, 1133, ImmunityTier::Modern);
    return ok;
}
R speed(C *c, A a) {
    int s = resolve_owner_from_args(c, a);
    if (demon(c, s).low)
        ++c->ws.preemptive_level[s];
    return ok;
}
R heal(C *c, A a) {
    int s = resolve_owner_from_args(c, a);
    // 魔灵王篇 S2-2，战阶结束时的续航不能让已归零的魔灵王复活（D47-0-2-）。
    if (demon(c, s).low && c->getPet(s).hp > 0)
        g_core->heal_amount(c, s, hpmax(c, s) / 3);
    return ok;
}
} // namespace
SOUL_PROGRAM(
    1133,
    {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &enter, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_ROUND_START, &begin, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, &speed, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_ROUND_END, &heal, false, false, SoulScope::STAGE, true)});
