// 2118、2119、2120 烛的明灭与攻击窗口。场景11701。
#include "counted_damage.h"
namespace {
EffectResult extinguish(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0];
    auto &candle = c->getPet(s).on_stage_storage[221300];
    if (any_int_or(candle)) {
        candle = 0;
        c->grant_skill_invalid(s, 1 - s, -1, 2118, SealKind::SEAL_ATTRIBUTE, 0, a.int_args[2], false);
    } else
        g_core->drain_hp(c, s, 1 - s, a.int_args[3]);
    return EffectResult::kOk;
}
EffectResult flameAmp(BattleContext *c, const EffectArgs &a) {
    c->ws.damage_add_pct[a.int_args[0]] += a.int_args[2];
    return EffectResult::kOk;
}
EffectResult ignite(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0];
    if (g_core->dispel_active_anomalies(c, s) > 0) {
        c->getPet(s).on_stage_storage[221300] = 1;
        register_next_rounds_effect(c, State::BATTLE_ROUND_START, s, 2119, a.int_args[2],
                                    {s, 1 - s, a.int_args[3]}, flameAmp);
    }
    return EffectResult::kOk;
}
EffectResult endure(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0];
    if (is_predator(c, 1 - s))
        counted_damage::reduce<2120>(c, s, a.int_args[2], a.int_args[3]);
    return EffectResult::kOk;
}
} // namespace
SKILL_EFFECT(2118, extinguish)
SKILL_EFFECT(2119, ignite)
SKILL_EFFECT(2120, endure)
constexpr int kCharges2120 = counted_damage::key(2120);
STATE_DISPLAY_FN(kCharges2120, "破命白夜行减伤", counted_damage::display)
