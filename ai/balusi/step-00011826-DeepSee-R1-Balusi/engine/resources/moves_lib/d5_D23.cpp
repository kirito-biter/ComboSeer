// D23 · 希拓 4622 第五技「神煌炎舞斩 37222」缺失效果 1002（夜跑 night-2，2026-09-28）
//
// 37222 链 = [1002, 942, 1960]、args [1, 3, 3]：1002=[1]（本文件）、942=[3]（已接）、
// 1960=[3]（已接——STAT_CLEAR 族首用例）。
// 4399 图鉴（神煌炎舞斩）："必中；若对手处于异常状态则先制+1；消除对手回合类效果，
// 消除成功则吸取对手最大体力的1/3；击败对手则令自身3回合内的能力提升状态无法被消除
// 或吸取"。
//
// 1002 "若对手处于异常状态则先制+1"：
//   - 选择时按技能的行参装入 MOVE_RIGHT，每次选技重新检查异常，首次也生效。
// 场景 390、9106。

#include "common.h"

namespace {
EffectResult effect_1002_conditional_priority(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) return EffectResult::kOk;
    const int owner = args.int_args[0];
    if (owner >= 0 && owner <= 1 && ctx->has_any_active_abnormal_status(1 - owner)) {
        ctx->ws.preemptive_level[owner] += args.int_args[2];
    }
    return EffectResult::kOk;
}
}  // namespace

SKILL_EFFECT(1002, effect_1002_conditional_priority);
