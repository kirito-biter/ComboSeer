// 2213 孤烛灯使。场景11701，入场逐槽核实实际吸取量，PP排名在消耗前取。
#include "common.h"
#include "../add17_common.h"
namespace {
using namespace a17;
EffectResult light(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a), t = 1 - s, prev = c->prev_on_stage_slot[s];
    c->getPet(s).on_stage_storage[221300] = 1;
    auto &bar = c->getPet(t).skills;
    int before[5], loss = 0;
    for (int i = 0; i < 5; ++i)
        before[i] = bar[i].pp;
    g_core->pp_reduce(c, t, 2);
    for (int i = 0; i < 5; ++i) {
        int n = before[i] - bar[i].pp;
        loss += n;
        if (prev >= 0 && n > 0) {
            auto &b = c->seerRobot[s].elfPets[prev].skills[i];
            if (b.pp >= 0)
                b.pp = std::min(b.maxPP, b.pp + n);
        }
    }
    if (loss >= 10) {
        for (int j : {s, t})
            for (int i = 0; i < 5; ++i)
                g_core->pp_restore_slot(c, j, c->on_stage[j], i);
    } else {
        g_core->pp_restore(c, t, 1, true);
        if (!status(c, s, 2, ChanceSource::SoulMark)) {
            for (int i = 0; i < 5; ++i)
                if (bar[i].pp > 1) {
                    g_core->pp_zero_slot(c, t, i, s);
                    g_core->pp_restore_points(c, t, i, 1);
                }
        }
    }
    return ok;
}
EffectResult dim(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a), burn = 2;
    auto &lit = c->getPet(s).on_stage_storage[221300];
    if (any_int_or(lit) && g_core->cure_anomalies(c, 1 - s, &burn, 1)) {
        lit = 0;
        status(c, s, 22, ChanceSource::SoulMark);
    }
    return ok;
}
EffectResult rankPP(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a);
    auto &mem = c->getPet(s).on_stage_storage;
    mem[221301] = 0;
    bool lit = any_int_or(mem[221300]);
    int u = lit ? 1 - s : s, i = c->roundChoice[u][1];
    if (c->roundChoice[u][0] != 1 || i < 0 || i >= 5)
        return ok;
    auto &bar = c->getPet(u).skills;
    int n = bar[i].pp;
    if (n <= 0)
        return ok;
    bool low = true, high = true;
    for (auto &b : bar) {
        if (b.pp > 0 && b.pp < n)
            low = false;
        if (b.pp > n)
            high = false;
    }
    if (lit) {
        if (low)
            c->ws.priority_nullified[u] = true;
        if (high)
            c->rule_center_.grant_hit_invalid(s, -1, 2213,
                                              static_cast<int>(HitInvalidMode::kEffectsOnly), 0,
                                              bar[i].type == SkillType::Attribute, EffectScope::ON_STAGE,
                                              c->round_effect_valid_id[s], 1, c->roundCount);
    } else {
        mem[221301] = int(low) + 2 * int(high);
        if (low)
            c->rule_center_.grant_penetrate(s, RuleCategory::PENETRATE_ATTACK, s, 1, true, false, 0, 1,
                                            c->roundCount, EffectScope::ON_STAGE, 2213,
                                            c->round_effect_valid_id[s]);
    }
    return ok;
}
EffectResult boost(BattleContext *c, const EffectArgs &a) {
    int s = resolve_owner_from_args(c, a), flags = any_int_or(c->getPet(s).on_stage_storage[221301]);
    if (flags & 1)
        c->ws.boost_pierced[1 - s] = true;
    if (flags & 2) {
        c->ws.ignore_shield[s] = true;
        c->ws.skill_power_view[s] = 2 * c->ws.skill_power_view[s];
    }
    return ok;
}
} // namespace
SOUL_PROGRAM(
    2213,
    {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &light, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, &rankPP, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_SKILL_EFFECT, &boost, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_SECOND_SKILL_EFFECT, &boost, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_OLD_ROUND_END_2, &dim, false, false, SoulScope::STAGE, true)});
