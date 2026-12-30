// https://wiki.biligame.com/seer/精灵:3847
// effect_icon 2004，局面依据见 docs/add-06.md
#include "common.h"
#include "add06_helpers.h"
namespace {
using namespace add06;
// effect_des 530，骸只统计己方尚未消逝的实体。
struct State2004 {
    int next = -1, hit = -1, lethal = -1;
    bool drain = false;
};
State2004 &state(C *c, int s) {
    return data<State2004>(c, s, 2004);
}
bool equipped(C *c, int s) {
    for (auto &sk : c->getPet(s).skills)
        if (sk.id == 38455)
            return true;
    return false;
}
void summon(C *c, int s) {
    c->extra_spirits[s].push_back({19, ExtraSpiritState::DEAD, 2526, s, c->on_stage[s]});
}
R start(C *c, A a) {
    int s = resolve_owner_from_args(c, a);
    if (equipped(c, s)) {
        // 2526：双方合计一只。天循道篇 M1-1a、vanishOneDeadForYanjiu 按甲乙顺序找。
        for (int side : {0, 1}) {
            if (!g_core->vanish_dead_spirits(c, side, 1, false)) continue;
            summon(c, s);
            break;
        }
    }
    // 189 已公开但对方第五尚未出手时，入场还看不到技能。到致死时再查携带。
    watch(c, s, EventType::EVENT_HP_EXHAUSTED, [s](C *w, const BattleEvent &e) {
        if (!equipped(w, s) || e.actor != s || e.target == s || state(w, s).lethal == w->roundCount)
            return;
        state(w, s).lethal = w->roundCount;
        // 六项全加，体力上限和当前体力一起涨；自己已倒下时不借此回到场上。
        const bool alive = w->getPet(s).hp > 0;
        for (int i = 0; i < 6; ++i) {
            auto ix = static_cast<NumericalPropertyIndex>(i);
            w->getPet(s).numericalBase[ix] += 50;
            if (ix != NumericalPropertyIndex::HP || alive) w->getPet(s).numericalProperties[ix] += 50;
        }
    });
    watch(c, s, EventType::EVENT_HIT, [s](C *w, const BattleEvent &e) {
        if (e.actor == s)
            state(w, s).hit = w->roundCount;
    });
    watch(c, s, EventType::EVENT_TAKE_DAMAGE, [s](C *w, const BattleEvent &e) {
        if (e.target != s || e.actor != 1 - s || e.damage_kind != int(DamageKind::NORMAL) ||
            e.amount <= 300)
            return;
        g_core->break_round_effects(w, 1 - s);
        g_core->deal_pink_damage(w, 1 - s, e.amount, DamageKind::PERCENT_VALUE, s);
        g_core->apply_anomaly(w, 1 - s, 7, random_anomaly_duration(), s);
    });
    return ok;
}
R ready(C *c, A a) {
    int s = resolve_owner_from_args(c, a);
    state(c, s).drain = c->has_any_active_abnormal_status(1 - s);
    if (state(c, s).next == c->roundCount) {
        ++c->ws.preemptive_level[s];
        c->ws.damage_add_pct[s] += 100;
    }
    return ok;
}
R after(C *c, A a) {
    int s = resolve_owner_from_args(c, a), t = 1 - s;
    if (state(c, s).drain && attack(c, s) && state(c, s).hit == c->roundCount)
        siphon(c, s, hpmax(c, t) / 3);
    if (!equipped(c, s))
        return ok;
    int count = 0;
    for (int i = 0; i < kOfficialAbnormalStatusSlotCount; ++i)
        count += g_core->has_active_anomaly(c, t, i);
    if (count >= 6)
        for (auto &x : c->extra_spirits[s])
            if (x.source_effect_id == 2526 && x.state == ExtraSpiritState::DEAD) {
                x.state = ExtraSpiritState::VANISHED;
                g_core->force_hp_to_zero(c, t, s);
                break;
            }
    return ok;
}
R end(C *c, A a) {
    int s = resolve_owner_from_args(c, a);
    if (attack(c, 1 - s) && c->ws.round_taken_attack_damage[s] < 300)
        state(c, s).next = c->roundCount + 1;
    return ok;
}
} // namespace
SOUL_PROGRAM(
    2004,
    {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &start, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, &ready, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_ACTION_END, &after, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_SECOND_ACTION_END, &after, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END, &end, false, false, SoulScope::STAGE,
                     true)});
