// effect_icon 804 / 1736，effect_info 2441。先按回合开始的血线分支，阶段末不重判。
#include "common.h"
#include <primitives/battle_primitives.h>
namespace {
constexpr int low = 108601, high = 108602, reflected = 244101;
STATE_DISPLAY(108601, "睡神低体保护", "bool")
STATE_DISPLAY(108602, "睡神高体效果", "bool")
EffectResult enterSleep(BattleContext* c, const EffectArgs& a) {
    int s = resolve_owner_from_args(c, a);
    const int threshold = c->getPet(s).soulMark.args.owned_int_args.at(4);
    c->register_damage_effect(DamagePhase::GUARD_DETECT, s, DamageEffectCategory::DETECT,
        [s, threshold](BattleContext* b, int) {
            const auto& d = b->resolvedDamage;
            if (d.defenderId == s && d.isRed && d.final < threshold &&
                b->getPet(s).on_stage_storage.count(high))
                g_core->apply_anomaly_checked(b, 1-s, 8, random_anomaly_duration(), s, 100, ChanceSource::SoulMark);
        });
    return EffectResult::kOk;
}
EffectResult dream(BattleContext* c, const EffectArgs& a) {
    int s = resolve_owner_from_args(c, a);
    auto& p = c->getPet(s);
    auto& mem = p.on_stage_storage;
    const auto& row = p.soulMark.args.owned_int_args;
    mem.erase(low);
    mem.erase(high);
    if (row.at(0) * p.hp < resolve_pet_max_hp(p)) {
        mem[low] = true;
        c->grant_skill_invalid(s, 1-s, c->on_stage[s], p.soulMark.id, SealKind::SEAL_ATTACK, 0, 1, true);
    } else if (row.at(2) * p.hp > resolve_pet_max_hp(p)) {
        mem[high] = true;
        if (mem.count(reflected)) c->ws.damage_add_pct[s] += row.at(3);
        else c->ws.damage_reduce_add[s][0] += row.at(3);
    }
    return EffectResult::kOk;
}
EffectResult dreamEnd(BattleContext* c, const EffectArgs& a) {
    int s = resolve_owner_from_args(c, a);
    auto& p = c->getPet(s);
    if (p.hp > 0 && p.on_stage_storage.count(low)) {
        int amount = p.soulMark.args.owned_int_args.at(1);
        if (p.soulMark.id == 2128) g_core->drain_hp_amount(c, s, 1-s, amount);
        else g_core->heal_amount(c, s, amount);
    }
    return EffectResult::kOk;
}
}
#define DREAM_NODES {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &enterSleep, false, false, SoulScope::STAGE, true), \
                     SoulMarkNodeRef(State::BATTLE_ROUND_START, &dream, false, false, SoulScope::STAGE, true), \
                     SoulMarkNodeRef(State::BATTLE_ROUND_END, &dreamEnd, false, false, SoulScope::STAGE, true)}
SOUL_PROGRAM(1086, DREAM_NODES)
SOUL_PROGRAM(2128, DREAM_NODES)
#undef DREAM_NODES
