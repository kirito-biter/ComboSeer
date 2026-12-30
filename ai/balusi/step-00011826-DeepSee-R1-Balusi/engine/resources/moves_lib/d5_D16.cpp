// D 组批产 · D16（2026-09-28，night-3；工单：docs_local/docs/05-任务清单/技能组批产工单.md）
//
//   镇世·乔特鲁德 4186 五技缺口四效果（760 两技共用已有；1187 已由 burn_trio 实现）：
//     1670 命中后{0}%令对手{1}，对手为自身天敌时概率提升{2}%，未触发则消除对手
//          回合类效果（34900 切片 [50,7,30]；{1}=7=疲惫）
//     833  当回合若未击败对手则回合结束时吸取对手最大体力的1/{0}（34900 切片 [3]）
//     840  击败对手则对方下只精灵出战时己方在场精灵吸取其最大体力的1/{0}
//          （34900 切片 [3] / 37295 切片 [2]）
//     1709 附加对手最大体力1/{0}的百分比伤害，未击败对手则恢复自身等量体力值
//          （37295 切片 [3]）
//
// 实现要点：
//   · 1670：概率 = {0} + (is_predator ? {2} : 0)，经 apply_anomaly_checked 申报
//     （亮节闸门管辖，掷点在闸门改写后）；未落地（被免/抗/弹/未中）→
//     break_round_effects 兜底消回合（1187 同族结构 + 天敌加成）。
//   · 833：AFTER_ACTION 桥（对手存活=未击败）→ OPPONENT_DEFEAT_STATUS 一次性节点
//     drain_hp（击败路径也必跑的共享桶，1386 同理由不用 BATTLE_ROUND_END）。
//   · 840：击败点确认免死、复活结算后的结果 → EVENT_ENTER_STAGE
//     watcher（TEAM、接线一次、消费一次）→ 对方下只登场时 drain_hp（actor=己方
//     在场侧，drain 原语内自取双方在场宠）。batch_b 67 同骨架、吸取版。
//   · 1709：每次攻击落地后结算附加伤害，目标仍存活才按实扣值等量回自。

#include "limited_skill.h"
#include "add09_carrier.h"

#include <any>
#include <memory>
#include <vector>

namespace {

void register_once_this_round(BattleContext* ctx, State trigger, int owner, int effect_id,
                              std::vector<int> ints, EffectFn fn) {
    Effect e(effect_id, 0, owner, 1, EffectArgs(std::move(ints)), fn);
    auto ce = std::make_unique<ContinuousEffect>(e, trigger, owner, 1, ctx->roundCount);
    ce->source_id_ = effect_id;
    ctx->register_skill_effect(trigger, owner, std::move(ce));
}

// ── 1670 概率疲惫（天敌加成）→ 未触发消回合；Args=[owner, opp, chance, anomaly, bonus] ──
EffectResult effect_1670_fatigue_or_break(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 5 || !g_core
        || !g_core->apply_anomaly_checked || !g_core->break_round_effects) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int opp = args.int_args[1];
    int chance = args.int_args[2];
    const int anomaly = args.int_args[3];
    const int predator_bonus = args.int_args[4];
    if (owner < 0 || owner > 1 || opp < 0 || opp > 1 || chance < 0 || predator_bonus < 0
        || !is_valid_abnormal_status_id(anomaly)) {
        return EffectResult::kOk;
    }
    if (is_predator(ctx, owner)) {
        chance += predator_bonus;   // 对手为自身天敌
    }
    const ApplyAnomalyResult r = g_core->apply_anomaly_checked(
        ctx, opp, anomaly, random_anomaly_duration(), owner, chance, ChanceSource::Skill);
    const bool landed = anomaly_triggered(r);
    if (landed) {
        return EffectResult::kOk;
    }
    (void)g_core->break_round_effects(ctx, opp);   // 未触发 → 消除对手回合类效果
    return EffectResult::kOk;
}

// ── 833 当回合未击败 → 回合结束时吸取对手最大体力 1/{n} ────────────────────────
EffectResult effect_833_round_end_drain(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core || !g_core->drain_hp) {
        return EffectResult::kOk;
    }
    const int self = args.int_args[0];
    const int opp = args.int_args[1];
    const int denom = args.int_args[2];
    if (self < 0 || self > 1 || opp < 0 || opp > 1 || denom <= 0) {
        return EffectResult::kOk;
    }
    // 官方 327、圣谕邪魇篇 M5-4。到未击败点双方均存活才结算。
    if (ctx->getPet(self).hp > 0 && ctx->getPet(opp).hp > 0)
        g_core->drain_hp(ctx, self, opp, denom);
    return EffectResult::kOk;
}

EffectResult effect_833_undeathed_bridge(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int self = args.int_args[0];
    const int opp = args.int_args[1];
    const int denom = args.int_args[2];
    if (self < 0 || self > 1 || opp < 0 || opp > 1 || denom <= 0) {
        return EffectResult::kOk;
    }
    if (ctx->getPet(opp).hp <= 0) {
        return EffectResult::kOk;   // 当回合击败了对手 → 不吸取
    }
    register_once_this_round(ctx, State::BATTLE_OPPONENT_DEFEAT_STATUS, self, 833,
                             {self, opp, denom}, &effect_833_round_end_drain);
    return EffectResult::kOk;
}

// ── 840 击败 → 对方下只出战时己方在场吸取其最大体力 1/{n} ──────────────────────
// 乔特鲁德 M1-4/M11-4：行动后归零可能还会触发圣光祝福，到 §10 才认击败。
EffectResult effect_840_kill_bridge(BattleContext* ctx, const EffectArgs& args) {
    const int self = args.int_args[0], opp = args.int_args[1], denom = args.int_args[2];
    const int slot = ctx->on_stage[opp];
    if (ctx->getPet(opp).hp > 0 || !ctx->pet_death_notified[opp][slot]
        || ctx->last_damage_actor[opp][slot] != self) return EffectResult::kOk;
    limited_skill::watch(ctx, self, 840, EventType::EVENT_ENTER_STAGE, WatcherScope::TEAM, 1,
        [self, opp, denom](BattleContext* c, const BattleEvent& e) {
            if (e.actor != opp) return false;
            g_core->drain_hp(c, self, opp, denom);
            return true;
        });
    return EffectResult::kOk;
}

EffectResult effect_840_drain_next_on_kill(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int self = args.int_args[0];
    const int opp = args.int_args[1];
    const int denom = args.int_args[2];
    if (self < 0 || self > 1 || opp < 0 || opp > 1 || denom <= 0) {
        return EffectResult::kOk;
    }
    register_once_this_round(ctx, State::BATTLE_OPPONENT_DEFEAT_STATUS, self, 840,
                             {self, opp, denom}, &effect_840_kill_bridge);
    return EffectResult::kOk;
}

// ── 1709 附加最大体力 1/{n} 百分比伤；未击败 → 等量回自 ────────────────────────
EffectResult effect_1709_pink_and_heal(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core
        || !g_core->deal_pink_damage) {
        return EffectResult::kOk;
    }
    const int self = args.int_args[0];
    const int opp = args.int_args[1];
    const int denom = args.int_args[2];
    if (self < 0 || self > 1 || opp < 0 || opp > 1 || denom <= 0) {
        return EffectResult::kOk;
    }
    if (ctx->getPet(opp).hp <= 0) return EffectResult::kOk;
    const int amount = max_hp_of(ctx, opp) / denom;
    g_core->deal_pink_damage(ctx, opp, amount, DamageKind::PERCENT_VALUE, self);
    // 「恢复自身等量体力」按标称量，不吃对手抗性（环·源 M1-2 实机，lab conditional.mjs 1709）。
    if (ctx->getPet(opp).hp > 0) g_core->heal_amount(ctx, self, amount);
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(1670, effect_1670_fatigue_or_break);
SKILL_EFFECT(833, effect_833_undeathed_bridge);
SKILL_EFFECT(840, effect_840_drain_next_on_kill);
SKILL_EFFECT(1709, effect_1709_pink_and_heal);
