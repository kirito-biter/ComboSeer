// J 组 J111 · 切换追击/伤害反馈族 —— 1779×15 / 855×13（2026-10-03，worktree ../agents/j111）
//
// 家族语义（effect_info 官方模板即权威）：
//   1779（arg_count=2）"对手下{0}次主动切换或死亡切换精灵时，在场精灵吸取对手下只
//        出场精灵最大体力的1/{1}"（含死亡切换——与 J98 1702 的"仅主动"面区分）
//   855（arg_count=1）"将下次受到的伤害{0}%反馈给对手"
//
// 实现口径：
//   - 1779 只计对手主动或死亡切换，同方重施刷新次数与分母。
//   - 855：本次在场下次受攻击伤害，以未截断的伤害值按比例反真伤。见 13636。
//
// 载体切片（unity 库 json_each 精确匹配 15/13=28；顺序切分 side_effect.arg_count
// 全载体自洽、零剩余，脚本核算 2026-10-03）：
//   1779 [次数,分母]：分散（无纯链——场景载体动工挑短链筛哑兄弟）
//   855 [反馈%]：分散（纯链 炽霆灼击 36478）
//
// 动工前置三查（2026-10-03 本 worktree 复核）：①内核 grep 1779/855 无硬编码
// ②effect_meta 无行 ③moves_lib/custom overrides 无注册——真缺口。
// 先例：J98 1702（ENTER_STAGE/SWAP 事件面+入队序教训）、J95 1073（TAKE_DAMAGE
//   一次性反噬）、drain_hp 原语（J42/J59）。
// 场景回归：test/scenario/scenario_2050_switch_drain_reflect.cpp（2050 号段，一文件两宏）。

#include "common.h"
#include "ratio_absorb.h"
#include "next_attack_36.h"

namespace {

constexpr int k1779CntBase = 990177900;   // +owner：剩余切换计数

// ── 1779 —— 对手下{0}次切换 → 在场精灵吸取对手下只 1/{1} ──
// int_args = [owner, target, count, denom]（args_num=2）。
EffectResult effect_1779_switch_drain(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1779, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 4, 1779, args,
                     "1779 布局=[owner,target,次数,分母]");
    const int owner = args.int_args[0];
    const int opp = args.int_args[1];
    const int count = args.int_args[2];
    const int denom = args.int_args[3];
    EFFECT_ARG_GUARD(owner >= 0 && owner <= 1 && opp >= 0 && opp <= 1 && owner != opp,
                     1779, args, "需要 owner/target ∈ {0,1}");
    EFFECT_ARG_GUARD(count > 0 && denom > 0, 1779, args, "需要 次数/分母 > 0");
    if (!g_core || !g_core->deal_pink_damage || !g_core->heal_amount) {
        return EffectResult::kOk;
    }
    ctx->plugin_storage[k1779CntBase + owner] = count;
    limited_skill::watch(ctx, owner, 1779, EventType::EVENT_ENTER_STAGE, WatcherScope::TEAM, 0,
        [owner, opp, denom](BattleContext* c, const BattleEvent& ev) {
            if (ev.actor != opp || (ev.switch_cause != int(SwitchCause::ACTIVE) &&
                                    ev.switch_cause != int(SwitchCause::DEATH))) return false;
            auto& storage = c->plugin_storage;
            auto it = storage.find(k1779CntBase + owner);
            if (it == storage.end()) return true;
            const int left = any_int_or(it->second);
            if (left <= 1) storage.erase(it);
            else it->second = left - 1;
            if (left > 0) ratio_absorb::apply(c, owner, opp, denom);
            return left <= 1;
        });
    return EffectResult::kOk;
}

// ── 855 —— 将下次受到的伤害{0}%反馈给对手 ──
// int_args = [owner, target, pct]（args_num=1）。
EffectResult effect_855_damage_reflect(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 855, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 3, 855, args,
                     "855 布局=[owner,target,反馈%]");
    const int owner = args.int_args[0];
    const int pct = args.int_args[2];
    EFFECT_ARG_GUARD(owner >= 0 && owner <= 1 && args.int_args[1] >= 0 && args.int_args[1] <= 1,
                     855, args, "需要 owner/target ∈ {0,1}");
    EFFECT_ARG_GUARD(pct > 0, 855, args, "需要 反馈% > 0");
    EFFECT_ARG_GUARD(g_core && g_core->deal_true_damage, 855, args, "需要真伤原语");
    next_attack::arm_reflect(ctx, owner, pct);
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(1779, effect_1779_switch_drain)
SKILL_EFFECT(855, effect_855_damage_reflect)

STATE_DISPLAY(990177900, "切换吸取剩余次数（方0）", "int")
STATE_DISPLAY(990177901, "切换吸取剩余次数（方1）", "int")
