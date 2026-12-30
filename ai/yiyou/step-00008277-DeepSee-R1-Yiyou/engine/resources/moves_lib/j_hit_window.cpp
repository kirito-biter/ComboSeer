// J 组 J67 · 受击窗族 —— 2 宏/34 载体（2026-10-03，worktree ../agents/j67）
//
// 家族语义（effect_info 模板即权威）：
//   1053 [3] {0}回合内对手使用攻击技能后使对手{1}，未触发则自身恢复最大体力的1/{2}
//   1226 [3] {0}回合内受到攻击伤害降低{1}点，回合结束时若当回合未受到攻击伤害则吸取对手{2}点体力
//
// 实现口径：
//   - 1053 = ⚠️ 归位 ROUND_END 窗（记档：对手 NONE/被控回合**不跑其 AFTER_ACTION 桶**
//     ——实测 R2 对手 NONE 时回血分支永不执行，703 对手侧窗方案在此族不成立）→
//     register_round_effect(State::BATTLE_ROUND_END, owner, rounds)（双侧执行、本人名下
//     每回合一次），tick 判 used_skill_this_round(opp)+selected_skill_is_attack(opp)：
//     真用了攻击技 → 申报制异常 apply_anomaly_checked({1})（J3 口径）；否则 →
//     heal_max_hp_fraction(self, 1/{2})（1290 口径）。触发时点较官方"攻击后"晚到回合末
//     （同回合语义不变，记档）。
//   - 1226：奥斯卡篇 M5-2，施放轮即可吸取。点减回调每次登场只挂一个，
//     重放刷新截止轮和断回合版本。未受到攻击伤害按本轮实际扣血判定。
//
// 载体切片（unity 库 json_each 精确匹配 17+17 计账；两族全属性技载体，无纯链——
// 场景走"兄弟全实现且良性"链，防链激活翻车）：
//   1053 [回合,异常码,分母]：26699 [48,1053,843]|[3,3,6,3,2,1]（48=免疫异常/843=先制，良性）
//   1226 [回合,减量,吸取点]：27619 [48,1226,861]|[4,3,300,300,4,2]（48/861=属性技PP减，良性）
//
// 动工前置三查（2026-10-03）：①内核 grep 1053/1226 无硬编码 ②
// custom_effect_overrides 无声明 ③moves_lib 并集无既有注册——真缺口。
// 场景回归：test/scenario/scenario_1540_hit_window.cpp（号段 1540-1549）。

#include "use_window.h"
#include "../absorb.h"

#include <primitives/battle_primitives.h>
#include <abnormal-system/abnormal-types.h>

namespace {

constexpr int kActionSelectSkill = 1;        // = BattleFsm::ActionType::SELECT_SKILL
constexpr int k1226Window = 990167200; // 在场存储，截止轮、版本、点数
constexpr int k1053LastSeqBase = 990167300;  // +owner：1053 对手 skill_use_seq 上次检查值

int j67_stor(const BattleContext* ctx, int key) {
    const auto it = ctx->plugin_storage.find(key);
    return it == ctx->plugin_storage.end() ? 0 : any_int_or(it->second);
}

// ── 1053 的回合末 tick —— payload={owner, opp, anomaly, denom} ──
EffectResult j67_1053_tick(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 4 || !g_core
        || !g_core->apply_anomaly_checked) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int opp = args.int_args[1];
    const int anomaly = args.int_args[2];
    const int denom = args.int_args[3];
    if (owner < 0 || owner > 1 || opp < 0 || opp > 1 || denom <= 0
        || !is_valid_abnormal_status_id(anomaly)) {
        return EffectResult::kOk;
    }
    // ★ "成功使用"判据（用户 2026-10-03 裁定：使用=成功使用出来，被控不算）：
    //   skill_use_seq 在执行主流程 ++（被控/嗑药/NONE 不动；miss/被盔算使用）→
    //   本回合 seq 较上次检查有增量 = 成功使用了技能；roundChoice 只记选择
    //   （被控也写 SELECT_SKILL），仅在 seq 有增量时用于判技能类型。
    //   last_seen 存 plugin_storage 跨回合（注册时以施放点为基线：对手先于施放的
    //   行动不计入窗口）。
    const int seq_key = k1053LastSeqBase + owner;
    const int cur_seq = ctx->skill_use_seq[opp];
    const int last_seen = j67_stor(ctx, seq_key);
    ctx->plugin_storage[seq_key] = cur_seq;
    if (cur_seq > last_seen && executed_skill_is_attack(ctx, opp)) {
        (void)g_core->apply_anomaly_checked(ctx, opp, anomaly, random_anomaly_duration(), owner,
                                            100, ChanceSource::Skill);
        return EffectResult::kOk;   // 触发：不回血
    }
    (void)heal_max_hp_fraction(ctx, owner, denom);   // 未触发 → 自身回 1/{2}
    return EffectResult::kOk;
}

// ── 1053 —— {0}回合内对手使用攻击技能后使对手{1}，未触发则自身恢复最大体力的1/{2} ──
// int_args = [owner, target, rounds, anomaly, denom]（args_num=3）。
EffectResult effect_1053_foe_attack_watch(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1053, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 5, 1053, args,
                     "1053 布局=[owner,target,回合,异常码,分母]");
    const int owner = args.int_args[0];
    const int opp = args.int_args[1];
    const int rounds = args.int_args[2];
    const int anomaly = args.int_args[3];
    const int denom = args.int_args[4];
    EFFECT_ARG_GUARD(owner >= 0 && owner <= 1 && opp >= 0 && opp <= 1 && owner != opp,
                     1053, args, "需要 owner/target ∈ {0,1}");
    EFFECT_ARG_GUARD(rounds > 0 && denom > 0 && is_valid_abnormal_status_id(anomaly), 1053,
                     args, "需要 回合/分母>0 且合法异常码");
    // 基线 = 施放时对手 seq（对手先于施放的行动不计入窗口；last_seen 由 tick 逐回合推进）
    ctx->plugin_storage[k1053LastSeqBase + owner] = ctx->skill_use_seq[opp];
    register_round_effect(ctx, State::BATTLE_ROUND_END, owner, 1053, rounds,
                          {owner, opp, anomaly, denom}, &j67_1053_tick);
    return EffectResult::kOk;
}

EffectResult j67_1226_round_end_tick(BattleContext* ctx, const EffectArgs& args) {
    const int owner = args.int_args[0];
    if (!ctx->ws.round_taken_attack_damage[owner])
        (void)absorb_hp::take(ctx, owner, 1-owner, args.int_args[1], DamageKind::FIXED);
    return EffectResult::kOk;
}

// ── 1226 —— {0}回合内受到攻击伤害降低{1}点，回合末未受击→吸取对手{2}点 ──
// int_args = [owner, target, rounds, flat, drain]（args_num=3）。
EffectResult effect_1226_flat_reduce_not_hit_drain(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1226, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 5, 1226, args,
                     "1226 布局=[owner,target,回合,减量,吸取点]");
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int rounds = args.int_args[2];
    const int flat = args.int_args[3];
    const int drain = args.int_args[4];
    EFFECT_ARG_GUARD(owner >= 0 && owner <= 1 && target >= 0 && target <= 1 && owner != target,
                     1226, args, "需要 owner/target ∈ {0,1}");
    EFFECT_ARG_GUARD(rounds > 0 && flat > 0 && drain > 0, 1226, args,
                     "需要 回合/减量/吸取点 > 0");
    register_window_from_now(ctx, State::BATTLE_OLD_ROUND_END_1, owner, 1226, rounds,
                             {owner, drain}, &j67_1226_round_end_tick);
    auto& state = ctx->getPet(owner).on_stage_storage;
    state[k1226Window + 1] = ctx->round_effect_valid_id[owner];
    state[k1226Window + 2] = flat;
    if (!state.insert_or_assign(k1226Window, ctx->roundCount + rounds).second)
        return EffectResult::kOk;
    ctx->register_damage_effect(
        DamagePhase::REDUCE_FLAT, owner, DamageEffectCategory::MITIGATE,
        [](BattleContext* c, int side) {
            auto& d = c->resolvedDamage;
            if (d.defenderId != side || !d.isRed || d.isDirect || d.final <= 0) return;
            const auto& data = c->getPet(side).on_stage_storage;
            if (!data.count(k1226Window) || c->roundCount >= any_int_or(data.at(k1226Window)) ||
                c->round_effect_valid_id[side] != any_int_or(data.at(k1226Window + 1))) return;
            d.final = std::max(0, d.final - any_int_or(data.at(k1226Window + 2)));
        }, EffectScope::ON_STAGE, BattleCallbackCopy::Audited);
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(1053, effect_1053_foe_attack_watch)
SKILL_EFFECT(1226, effect_1226_flat_reduce_not_hit_drain)
