// E10 · 吸取/回复转化族批产（2026-09-29，工单：docs_local/docs/05-任务清单/E组批量效果工单.md E10）
//
// 家族成员（effect_info 模板 × args_num）：
//   703（2 参 [rounds, denom]）"{0}回合内若对手使用属性技能降低对手最大体力的1/{1}"
//       —— 破魂引玉 17093 [2,3]、裂天蔽日 23813 [1,1]、灭世万法 23905 [3,4] 等 40 技。
//   417（2 参 [rounds, pct]）  "{0}回合内自身攻击技能造成伤害的{1}%会恢复自身体力"
//       —— 幻灭击 15436 [3,30]、残影追命啸 16648 [1,40]、爆魔花仙炮 17568 [2,50] 等 38 技。
//   1449（2 参 [rounds, denom]）"{0}回合内对手无法通过自身技能恢复体力且受到原本恢复量
//       1/{1}的百分比伤害" —— 石鬼守护 27437 [3,3]、寒冬润养 26996 [3,3]、海水倒流 27124
//       [3,3] 等 39 技。
//
// 动工三查（2026-09-29）：内核无 703/417/1449 硬编码；moves_lib 无既有 SKILL_EFFECT ——
// 真缺口。
//
// 落点：
// ★ 703 监听对手用属性技，按其最大体力比例造成伤害（天启 1298「扣除
//   最大体力的1/4"同语族），非上限削减（883 的上限语义带"上限"字样，记档待实测翻案）。
// ★ 417 = 1249 吸血同通道（读最终攻击伤害 ×pct% → heal_amount），
//   套 InRounds 窗口 tick：owner acting && 真点技 && 是攻击技 && raw>0 → 回血。
//   heal_amount 天然吃封回血/恢复修正门（"会恢复自身体力"是回复不是直写）。
// ★ 1449：以被拦截的原始回复量计算反噬，实际回血仍为零。
#include "common.h"
#include "add02_heal.h"
#include "limited_skill.h"

#include <algorithm>
#include <memory>
#include <vector>

namespace {

// ── AFTER_ACTION 桶的当前行动方（d_fifth_skills 同款）────────────────────────
int bucket_acting_side(const BattleContext* ctx) {
    if (!ctx) {
        return -1;
    }
    const int first = ctx->preemptive_right == PreemptiveRight::SEER_ROBOT_2 ? 1 : 0;
    switch (ctx->currentState) {
        case State::BATTLE_FIRST_AFTER_ACTION:
        case State::BATTLE_FIRST_ACTION_END:
            return first;
        case State::BATTLE_SECOND_AFTER_ACTION:
        case State::BATTLE_SECOND_ACTION_END:
            return 1 - first;
        default:
            return -1;
    }
}

// 417 在自身行动后结算。
void register_after_action_window_on(BattleContext* ctx, int bucket_owner, int effect_id,
                                     int rounds, const std::vector<int>& ints, EffectFn fn) {
    if (!ctx || bucket_owner < 0 || bucket_owner > 1 || rounds <= 0 || !fn) {
        return;
    }
    for (const State st :
         {State::BATTLE_FIRST_AFTER_ACTION, State::BATTLE_SECOND_AFTER_ACTION}) {
        Effect e(effect_id, 0, bucket_owner, rounds, EffectArgs(ints), fn);
        auto ce = std::make_unique<ContinuousEffect>(e, st, bucket_owner, rounds,
                                                     ctx->roundCount);
        ce->source_id_ = effect_id;
        ctx->register_skill_effect(st, bucket_owner, std::move(ce));
    }
}

// ── 703 —— {0}回合内若对手使用属性技能，降低对手最大体力的1/{1} ────────────────
EffectResult effect_703_opp_status_punish(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 703, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_count >= 4, 703, args, "需要 [owner,target,rounds,denom]");
    const int owner = args.int_args[0];
    const int opp = args.int_args[1];
    const int rounds = args.int_args[2];
    const int denom = args.int_args[3];
    EFFECT_ARG_GUARD(owner >= 0 && owner <= 1 && opp >= 0 && opp <= 1, 703, args,
                     "owner/target 越界");
    if (rounds <= 0 || denom <= 0) {
        return EffectResult::kOk;
    }
    limited_skill::during(ctx, owner, 703, EventType::EVENT_SKILL_USED, rounds,
        [owner, opp, denom](BattleContext* c, const BattleEvent& ev) {
            if (ev.actor != opp || !ev.used_attribute || c->getPet(opp).hp <= 0) return;
            g_core->deal_pink_damage(c, opp, max_hp_of(c, opp) / denom,
                                     DamageKind::PERCENT_VALUE, owner);
        });
    return EffectResult::kOk;
}

// ── 417 —— {0}回合内自身攻击技能造成伤害的{1}%会恢复自身体力 ──────────────────
EffectResult effect_417_lifesteal_tick(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core || !g_core->heal_amount) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int pct = args.int_args[2];
    if (owner < 0 || owner > 1 || pct <= 0) {
        return EffectResult::kOk;
    }
    if (bucket_acting_side(ctx) != owner) {
        return EffectResult::kOk;
    }
    if (!executed_skill_this_round(ctx, owner) || !executed_skill_is_attack(ctx, owner)) {
        return EffectResult::kOk;   // 攻击技能造成伤害才触发
    }
    // 圣光灵神篇 M4-4，L4-：本次实打 377 回复 263，不取管线前公式值。
    const auto& hit = ctx->resolvedDamage;
    if (hit.attackerId != owner || hit.final <= 0) {
        return EffectResult::kOk;
    }
    (void)g_core->heal_amount(ctx, owner, hit.final * pct / 100);
    return EffectResult::kOk;
}

EffectResult effect_417_lifesteal_window(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 417, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_count >= 4, 417, args, "需要 [owner,target,rounds,pct]");
    const int owner = args.int_args[0];
    const int opp = args.int_args[1];
    const int rounds = args.int_args[2];
    const int pct = args.int_args[3];
    EFFECT_ARG_GUARD(owner >= 0 && owner <= 1 && opp >= 0 && opp <= 1, 417, args,
                     "owner/target 越界");
    if (rounds <= 0 || pct <= 0) {
        return EffectResult::kOk;
    }
    register_after_action_window_on(ctx, owner, 417, rounds, {owner, opp, pct},
                                    &effect_417_lifesteal_tick);
    return EffectResult::kOk;
}

// 1449：只封对手自身技能的恢复，被封的原回复量按 1/denom 转成百分比伤害。
EffectResult effect_1449_heal_block(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(args.int_count >= 4 && args.int_args[2] > 0 && args.int_args[3] > 0,
                     1449, args, "缺封疗回合或反噬分母");
    skill_heal::block(ctx, args.int_args[0], 1449, args.int_args[2], args.int_args[3]);
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(703, effect_703_opp_status_punish);
SKILL_EFFECT(417, effect_417_lifesteal_window);
SKILL_EFFECT(1449, effect_1449_heal_block);
