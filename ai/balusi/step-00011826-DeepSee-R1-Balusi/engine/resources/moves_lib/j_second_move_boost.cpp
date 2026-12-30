// 1718 后手攻击提升，敌方血量更高时再走独立增伤乘区。只影响本次。
#include "common.h"

#include <primitives/battle_primitives.h>
#include <numerical-calculation/calculation.h>

namespace {

constexpr int k1718AuditBase = 990171800;   // + owner*2：本次总乘区（100+delta）

// ── 1718 —— 后出手时造成的攻击伤害提升{0}%，对手体力高于自身时额外提升{1}% ──
// int_args = [owner, target, pct, extra]（args_num=2）。
EffectResult effect_1718_second_move_boost(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1718, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 4, 1718, args,
                     "1718 布局=[owner,target,pct,extra]");
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int pct = args.int_args[2];
    const int extra = args.int_args[3];
    EFFECT_ARG_GUARD(owner >= 0 && owner <= 1 && target >= 0 && target <= 1 && owner != target,
                     1718, args, "需要 owner/target ∈ {0,1}");
    if (acting_side_is_first(ctx)) {
        return EffectResult::kOk;   // 仅后出手时生效
    }
    // 术语九「提升 n%，若 XX 则伤害额外提升 m%」合计为通用增伤 n+m，同 1686。
    const bool higher = ctx->getPet(target).hp > ctx->getPet(owner).hp;
    const int total = pct + (higher ? extra : 0);
    ctx->ws.damage_add_pct[owner] += total;
    ctx->plugin_storage[k1718AuditBase + owner * 2] = 100 + total;
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(1718, effect_1718_second_move_boost)
