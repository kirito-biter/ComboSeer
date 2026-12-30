// D26 · 无极圣武 4800 第五技「圣武·虚极拓世 38088」缺失效果 1395、2343、1709、2252
//（夜跑 night-2，2026-09-28）
//
// 38088 链 = [1395, 2343, 776, 1709, 2252]、args [1, 3, 2]：1395=[]（本文件）、
//   2343=[]（本文件）、776=[1]（round_window.cpp 已接）、1709=[3]（d5_D16）、2252=[2]（本文件）。
// 4399 图鉴（圣武·虚极拓世）："必中；若先出手则必定打出致命一击；对手每处于1回合的
// 威怯1回合内令对手技能无效；下1回合自身造成的攻击伤害翻倍；附加对手最大体力1/3的
// 百分比伤害，未击败对手则恢复自身等量体力值；击败对手后自身免疫下2次受到的异常状态"。
//
// 1395 "若先出手则必定打出致命一击"：
//   - 在攻击结算前标记致命一击。battleFsm 的攻击公式已读此标记并应用暴击倍率、
//     抗性和破防，额外叠加通用增伤会把一次暴击重复计算（场景9107）。
// 2343 "对手每处于1回合的威怯1回合内令对手技能无效"：
//   - 威怯读对手 on_stage_storage[kWujiWeiqieKey]（wuji_shengwu_runtime.h 发布槽，
//     绝对失效回合模型，剩余 = end - roundCount）；封 = SEAL_ALL（攻/属都无效）
//     duration = 威怯剩余回合（每 1 回合威怯换 1 回合无效）。
// 1709 由 d5_D16.cpp 唯一注册。2252 在每次击败后结算，不保留整场已注册标志。
// 场景回归：test/scenario/scenario_420_wuji_4800_1395_2343_1709_2252.cpp。

#include "common.h"

#include "../wuji_shengwu_runtime.h"

namespace {

// ── 1395 —— 若先出手则必定打出致命一击──
EffectResult effect_1395_first_mover_crit(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    if (!acting_side_is_first(ctx)) {
        return EffectResult::kOk;   // 后手：不满足"先出手"
    }
    ctx->crit_happened[owner] = true;          // 暴击旗标（下游消费方可见）
    return EffectResult::kOk;
}

// ── 2343 —— 对手每处于1回合的威怯1回合内令对手技能无效 ──
EffectResult effect_2343_weiqie_seal(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2 || !g_core || !g_core->seal_skill) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    if (owner < 0 || owner > 1 || target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    const int opp_slot = ctx->on_stage[target];
    auto& opp_storage = ctx->seerRobot[target].elfPets[opp_slot].on_stage_storage;
    if (!wuji_mark_active(opp_storage, kWujiWeiqieKey, ctx->roundCount)) {
        return EffectResult::kOk;   // 对手没有生效中的威怯
    }
    const int end = any_int_or(opp_storage[kWujiWeiqieKey]);
    const int rounds = end - ctx->roundCount;
    if (rounds <= 0) {
        return EffectResult::kOk;
    }
    // "技能无效" = 攻/属全封（SEAL_ALL），回合型 = 威怯剩余回合
    g_core->seal_skill(ctx, /*source=*/owner, /*target=*/target, /*effect_id=*/2343,
                       /*attribute=*/true, /*attack=*/true, /*count=*/0,
                       /*duration_rounds=*/rounds, /*penetrable=*/false, // 203448_08 T5：挡住茉蕊儿第五
                       /*source_slot=*/-1, EffectScope::ON_STAGE, /*hit_invalid=*/false,
                       /*chance_pct=*/100, /*consumed_when_pierced=*/false);
    return EffectResult::kOk;
}

// ── 2252 击败后：击败对手 → 免疫下{0}次异常 ──
EffectResult effect_2252_immune_tick(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int counts = args.int_args[2];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || counts <= 0) {
        return EffectResult::kOk;
    }
    if (ctx->getPet(target).hp > 0) {
        return EffectResult::kOk;   // 未击败：不武装
    }
    // 次数型全异常免疫（2087 grant_immunity counts 型同款）
    ctx->grant_immunity(owner, ImmunityType::ANOMALY, /*coverage=*/~0ULL,
                        /*anomaly_mask=*/0, /*duration_rounds=*/0,
                        /*source_id=*/2252, /*soul_immunity=*/false,
                        EffectScope::ON_STAGE, /*counts=*/counts,
                        /*source_effect_id=*/2252);
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(1395, effect_1395_first_mover_crit);
SKILL_EFFECT(2343, effect_2343_weiqie_seal);
SKILL_EFFECT(2252, effect_2252_immune_tick);
