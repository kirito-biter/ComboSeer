// 869 按 effect_info：附加速度比例的百分比伤害，逐次增长。只挂本次攻击。
#include "common.h"

#include <primitives/battle_primitives.h>

namespace {

// 869 审计槽基址（F9 782 口径；+owner）。
constexpr int kAudit869Base = 990086910;

// ── 869 —— 附加自身速度{0}%的百分比伤害，每次触发增加{1}%，最高{2}% ──
// int_args = [owner, target, {0}基值, {1}增量, {2}上限]（args_num=3）。
EffectResult effect_869_speed_rider_accum(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 869, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 5, 869, args,
                     "869 布局=[owner,target,基值,增量,上限]");
    const int owner = args.int_args[0];
    const int base = args.int_args[2];
    const int inc = args.int_args[3];
    const int cap = args.int_args[4];
    EFFECT_ARG_GUARD(owner >= 0 && owner <= 1, 869, args, "owner 越界");
    EFFECT_ARG_GUARD(base > 0 && inc > 0 && cap >= base, 869, args,
                     "需要 基值>0 且 增量>0 且 上限>=基值");
    if (!g_core || !g_core->deal_pink_damage) {
        return EffectResult::kOk;
    }
    // 乌拉诺斯 M1-3：本次在场才累积，审计槽只记录结果。
    auto& memory = ctx->getPet(owner).on_stage_storage;
    memory.try_emplace(kAudit869Base, base);
    ctx->register_damage_effect(
        DamagePhase::DETECT, owner, DamageEffectCategory::DETECT,
        [owner, inc, cap, serial=ctx->skill_use_seq[owner], round=ctx->roundCount](BattleContext* c, int bucket_owner) {
            if (!c || c->roundCount != round || c->skill_use_seq[owner] != serial || bucket_owner != owner || !g_core || !g_core->deal_pink_damage) {
                return;
            }
            const DamageSnapshot& d = c->resolvedDamage;
            if (d.attackerId != owner || d.defenderId < 0 || d.defenderId > 1) {
                return;
            }
            if (!d.isRed || d.final <= 0) {
                return;   // 有红伤落地才算"触发"
            }
            const int pct = any_int_or(c->getPet(owner).on_stage_storage[kAudit869Base]);
            if (pct <= 0) {
                return;
            }
            const int speed =
                c->ws.getTempAbilityValue(owner, NumericalPropertyIndex::SPEED);
            if (speed > 0) {
                (void)g_core->deal_pink_damage(c, d.defenderId, speed * pct / 100, DamageKind::PERCENT_VALUE, owner);
            }
            // 每次触发后累积（封顶 {2}）。
            const int next = std::min(pct + inc, cap);
            c->getPet(owner).on_stage_storage[kAudit869Base] = next;
            c->plugin_storage[kAudit869Base + owner] = next;
        });
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(869, effect_869_speed_rider_accum);
