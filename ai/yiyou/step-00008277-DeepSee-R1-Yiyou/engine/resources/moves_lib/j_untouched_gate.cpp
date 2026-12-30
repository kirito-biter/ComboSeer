// J 组 J153 · 未受击门族 —— 2 宏/23 载体（2026-10-04，worktree ../agents/j153）
//
// 家族语义（effect_info 模板即权威；切片脚本核算 2026-10-04）：
//   819  [值类型码,pct] "出手时本回合若未受到攻击伤害，则附加自身{0}值{1}%的百分比
//     伤害，并恢复等量体力" —— 门=本回合未挨过**攻击伤害**（NORMAL 红伤旗）；
//     rider=FIXED stat×{1}%（4399 多载体逐字"固定伤害" > 模板"百分比"字样，
//     1024 判例；恢复等量=按 rider 实际落地 dealt 回，J6 2274 口径）。
//     ⚠️ {0} 值类型码按**语义序**属性（0=攻击、2=特攻、4=速度——暗伺瞬影[2] 4399
//     "特攻值"、异次元神笔[4] 4399 "速度值"双互证）；风暴离子电流[2] 4399 写
//     "攻击力"系文本误差，记档。值读 ws.getTempAbilityValue 视图（吃升降）。
//   1708 [rounds,down] "出手时本回合若未受到伤害则对手下{0}回合先制-{1}"
//     —— 携带时开始记伤，出手时就确定接下来两回合是否降先制。
//
// 819 受击旗机制（J42 1320 置旗直系）：
//   施放时挂**全战场长**（rounds=9999）EVENT_TAKE_DAMAGE 自侧 watcher（TEAM scope）：
//   每次挨打置旗 plugin_storage[kFlagBase + roundCount*2 + side]（任意伤害旗 /
//   仅 NORMAL 红伤旗两套）；门在结算时点读旗（key=当回合）。
//   ⚠️ 记档（首施放盲区）：watcher 自首次施放才置旗——**首次施放回合**的施放前
//   受击不可见（后手先挨打再首施放时门会误开）。后续回合旗齐全；彻底闭环需引擎级
//   per-round 受击台账（battleFsm 共享热点，非夜跑可动，R 组候选）。
//
// 载体切片（unity 库 side_effect.arg_count 切分 12+11=23 全载体自洽、零剩余）：
//   819  [值类型码,pct] ×12：[0,50]×5、[2,50]×3、[4,50]×2、[4,40]×2
//     纯链：板凳毛伏击 32586 [0,50]（物）、暗伺瞬影 33864 [2,50]（特）
//   1708 [rounds,down] ×11：[1,2]×5、[2,2]×3、[2,1]、[3,2]、[1,1]
//     纯链：觉 28296 [1,2]（属）、虚滞 37639 [1,1]（特）
//
// 动工前置三查（2026-10-04 复核工单结论）：①内核 grep 3 id 无行为硬编码
//   ②custom_effect_overrides 零行 ③moves_lib 全 worktree 并集无注册——真缺口。
// 先例：J42 1320（置当回合旗）、J14 1024/1123（NextRounds MOVE_RIGHT 先制 tick）、
//   J6 2274（dealt 回血口径）、判据统一 §四点五（NORMAL=攻击伤害门）。
// 场景回归：test/scenario/scenario_2550_untouched_gate.cpp（号段 2550-2559）。

#include "common.h"

#include <entities/numerical-properties.h>

namespace {

// 旗键：+roundCount*2+side（每回合每方一格；watcher 全战场长持续置旗）。
// 1708 下回合先制下降。
EffectResult j153_1708_tick(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2) {
        return EffectResult::kOk;
    }
    const int opp = args.int_args[0];
    const int down = args.int_args[1];
    if (opp < 0 || opp > 1 || down <= 0) {
        return EffectResult::kOk;
    }
    ctx->ws.preemptive_level[opp] -= down;
    return EffectResult::kOk;
}

// 记录任意来源实际伤害，不能把出手之后才受到的伤害倒算进来。
constexpr int kLastHurt1708 = 17080001;
void arm_1708(BattleContext* ctx, int owner, int, int id) {
    ctx->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE, owner, ctx->roundCount,
        0, false, [owner](BattleContext* c, const BattleEvent& ev) {
            if (ev.target == owner && ev.amount > 0)
                c->getPet(owner).on_stage_storage[kLastHurt1708] = c->roundCount;
        }, WatcherScope::TEAM, 0, id, BattleCallbackCopy::Audited);
}

// ── 1708 —— 出手时本回合未受到伤害 → 对手下{0}回合先制-{1} ──
EffectResult effect_1708_untouched_preempt_down(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1708, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 4, 1708, args,
                     "1708 布局=[owner,target,rounds,down]");
    const int self = args.int_args[0];
    const int opp = args.int_args[1];
    EFFECT_ARG_GUARD(self >= 0 && self <= 1 && opp >= 0 && opp <= 1 && opp != self, 1708,
                     args, "需要 owner/target ∈ {0,1}");
    EFFECT_ARG_GUARD(args.int_args[2] > 0 && args.int_args[3] > 0, 1708, args,
                     "需要 回合/降级 > 0");
    const auto& history = ctx->getPet(self).on_stage_storage;
    const auto hurt = history.find(kLastHurt1708);
    if (ctx->ws.round_taken_attack_damage[self] > 0 ||
        (hurt != history.end() && any_int_or(hurt->second) == ctx->roundCount))
        return EffectResult::kOk;
    register_next_rounds_effect(ctx, State::BATTLE_FIRST_MOVE_RIGHT, self, 1708,
                                args.int_args[2], {opp, args.int_args[3]}, &j153_1708_tick);
    return EffectResult::kOk;
}

}  // namespace

CARRY_EFFECT(1708, arm_1708)
SKILL_EFFECT(1708, effect_1708_untouched_preempt_down);
