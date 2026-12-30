// effect_info 1818、词条313。免疫需可被1788等前置判定识别，反弹取抗性后实际免疫量。
#include "limited_skill.h"
namespace {
EffectResult reflect(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(args.int_count >= 3 && args.int_args[2] > 0, 1818, args, "回合");
    const int side = args.int_args[0], rounds = args.int_args[2];
    const int epoch = ctx->round_effect_valid_id[side];
    ctx->grant_immunity(side, ImmunityType::PINK_DAMAGE, coverage_all(), 0, rounds, 1818,
                        false, EffectScope::ON_STAGE, 0, 1818, ImmunityTier::Modern,
                        [side, epoch](const BattleContext* c, int) {
                            return c->round_effect_valid_id[side] == epoch;
                        });
    limited_skill::during(ctx, side, 1818, EventType::EVENT_DAMAGE_IMMUNED, rounds,
        [side](BattleContext* c, const BattleEvent& ev) {
            if (ev.target != side || ev.actor != 1 - side || ev.amount <= 0) return;
            const auto kind = static_cast<DamageKind>(ev.damage_kind);
            if (kind != DamageKind::FIXED && kind != DamageKind::PERCENT &&
                kind != DamageKind::PERCENT_VALUE) return;
            // 镜像不可反复反弹。事件给的是点数，百分比不能再按上限换算一次。
            if (c->is_immune(ev.actor, ImmunityType::PINK_DAMAGE, c->currentState)) return;
            const auto saved = c->resolvedPink;
            g_core->deal_pink_damage(c, ev.actor, ev.amount,
                kind == DamageKind::FIXED ? kind : DamageKind::PERCENT_VALUE, side);
            c->resolvedPink = saved;
        });
    return EffectResult::kOk;
}
} // namespace
SKILL_EFFECT(1818, reflect)
