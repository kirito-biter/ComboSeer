// effect_info 2316、2527–2532。印记由魂印维护，实时判下降，击败收益延至下回合。见 docs/add-02.md
#include "add02_common.h"
#include "../add02_marks.h"
namespace {
using namespace add02;
R blind(C *c, A a) {
    int s = a.int_args[0], n = a.int_args[2];
    c->rule_center_.grant_seal(
        s, c->on_stage[s], 2316, 1 - s, SealKind::SEAL_ATTACK, 0, n, true, EffectScope::ON_STAGE,
        [](C *b, int, int, bool) { return has(b, 0, -1) || has(b, 1, -1); }, c->round_effect_valid_id[s],
        false, c->round_effect_start_round(s, n, EffectWindowKind::InRounds));
    return ok;
}
R stop(C *c, A a) {
    int s = a.int_args[0], t = 1 - s, id = a.int_args[3], n = a.int_args[2];
    int start = c->round_effect_start_round(s, n, EffectWindowKind::InRounds);
    for (State st : {State::BATTLE_FIRST_ACTION_START, State::BATTLE_SECOND_ACTION_START})
        later(
            c, t, 2529, st,
            [](C *b, A p) {
                int i = p.int_args[1];   // 绑对手回合类：对手换下或被断才没，自己换下仍在（Fight Lab M4-2）
                if (g_core->has_active_anomaly(b, 1 - i, p.int_args[2]))
                    b->suppress_extra_action(1 - i);
                return ok;
            },
            {t, s, id}, n, start - c->roundCount);
    return ok;
}
R amp(C *c, A a) {
    c->ws.damage_add_pct[a.int_args[0]] += five::total(c) * a.int_args[2];
    return ok;
}
R guard(C *c, A a) {
    int s = a.int_args[0], n = five::total(c, true) / a.int_args[2] * a.int_args[3];
    if (n > 0)
        c->grant_immunity(s, ImmunityType::PINK_DAMAGE, coverage_all(), 0, n, 0, false, EffectScope::TEAM, 0,
                          2527);
    return ok;
}
R recover(C *c, A a) {
    int s = a.int_args[0], d = a.int_args[2], pct = a.int_args[3];
    c->event_center_.register_watcher(
        EventType::EVENT_OPPONENT_DEFEATED, s, c->roundCount, 1, false,
        [=](C *b, const BattleEvent &e) {
            if (e.actor != s) return;
            register_next_rounds_effect(
                b, State::BATTLE_ROUND_START, s, 2528, 1, {s, 1 - s, d, pct}, [](C *x, A p) {
                    int i = p.int_args[0],
                        amount = heal_max_hp_fraction(x, i, p.int_args[2]) * p.int_args[3] / 100;
                    x->getPet(i).on_stage_storage[252801] = amount;
                    return ok;
                });
        },
        WatcherScope::ON_STAGE, c->watcher_valid_id[s], 2528);
    return ok;
}
R sample_bench(C *c, A a) {
    five::sample(c,a.int_args[0]);
    return ok;
}
void track_bench(C *c,int s,int,int id) {
    if(!c->plugin_storage.emplace(66025320+s,true).second)return;
    for(State st:{State::BATTLE_ROUND_START,State::BATTLE_OLD_ROUND_END_2}){
        Effect e(id,0,s,-1,EffectArgs(std::vector<int>{s}),sample_bench);
        auto ce=std::make_unique<ContinuousEffect>(e,st,s,-1,c->roundCount);
        ce->scope_=EffectScope::TEAM;
        c->register_skill_effect(st,s,std::move(ce));
    }
}
CARRY_EFFECT(2532,track_bench)
R siphon(C *c, A a) {
    int s = a.int_args[0], t = 1 - s;
    auto &m = five::ledger(c, s);
    int n = any_int_or(m[253320]) / a.int_args[2] * a.int_args[3];
    n = std::min(n, max_hp_of(c, t) * a.int_args[4] / 100);
    if (n <= 0) return ok;
    // 直接汲取，不吃抗性和护罩；每只不在场精灵都按汲取量恢复（Fight Lab 帝皇铠甲 M1-1 实机）。
    if (c->getPet(t).hp <= 0) return ok;
    g_core->deal_true_damage(c, t, n, s);
    for (int j = 0; j < 6; j++) {
        auto &p = c->seerRobot[s].elfPets[j];
        if (j != c->on_stage[s] && p.hp > 0) p.hp = std::min(p.numericalBase.arr[5], p.hp + n);
    }
    return ok;
}
} // namespace
SKILL_EFFECT(2316, blind)
SKILL_EFFECT(2529, stop)
SKILL_EFFECT(2531, amp)
SKILL_EFFECT(2527, guard)
SKILL_EFFECT(2528, recover)
SKILL_EFFECT(2532, siphon)
