// 圣甲·盖亚 3056 技能组 —— 缺口效果族（DB 模板已核对 effect_info，2026-09-20）
//
// 套件 20 技中 13 个效果号引擎已有实现（4/5/31/33/43/48/58/60/191/408/478/481/521/585/776），
// 本文件补 8 个缺口；第 9 个新原语 cure_anomalies（544 需要的选择性解异常）在 core。
//   402  后出手时，额外附加{0}点固定伤害           —— 圣战之拳 [100]
//   456  若对手体力不足{0}则直接秒杀               —— 天威凛怒拳 [300]
//   459  附加对手防御值{0}%的百分比伤害             —— 碎星机动拳 [40]
//   544  解除自身的烧伤、冻伤、中毒状态             —— 逆转机甲（其余段 3/43/58/481 已有）
//   806  {0}回合内若对手使用攻击技能则使用后令自身全属性+{1} —— 霸威冠宇 [3,1]
//   826  当回合击败对手则下回合开始后随机附加{0}种异常状态   —— 天威凛怒拳 [1]
//   859  吸收对手能力提升，吸收成功减少对手1/{0}最大体力      —— 狂绝冲撞 [3]
//   894  吸取对手{0}点体力，体力低于对手时吸取效果翻倍        —— 圣甲气魄 [200]
//
// 口径备注：
//   ★ 459 是"**百分比伤害**"档（吃百分比抗性/护罩）——数值 = 对手防御值×{0}%，
//     走 PERCENT_VALUE（值已算好、档位仍属百分比）。防御值读本体 DEF（等级变动场景待实测）。
//   ★ 806 的三轮挂在施放者名下，对手用技后才安排本次行动后的强化。
//   ★ 826 仅当本回合收到己方击败对手的事件才登记下回合效果。
//   ★ 859 的"吸收"= 把对手的**正等级**转移给自己（stat_change 双向写，本体/视图同步）；
//     吸收总量 > 0 才算成功。894 的吸取回血按**结果口径**（实际落到体力的量，同 1892 修正）。
#include "common.h"
#include "../absorb.h"
#include "limited_skill.h"

namespace {

// ── 402 —— 后出手时，额外附加{0}点固定伤害 ──
EffectResult effect_402_second_mover_extra(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core || !g_core->deal_pink_damage) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int amount = args.int_args[2];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || amount <= 0) {
        return EffectResult::kOk;
    }
    if (!ctx->is_second_mover(owner)) {
        return EffectResult::kOk;   // 先出手：不附加
    }
    g_core->deal_pink_damage(ctx, target, amount, DamageKind::FIXED, owner);
    return EffectResult::kOk;
}

// ── 456 —— 若对手体力不足{0}则直接秒杀（归零原语：护盾/护罩/减伤不参与）──
EffectResult effect_456_low_hp_execute(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core || !g_core->force_hp_to_zero) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int threshold = args.int_args[2];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || threshold <= 0) {
        return EffectResult::kOk;
    }
    if (ctx->getPet(target).hp >= threshold) {
        return EffectResult::kOk;   // 体力充足：不触发
    }
    g_core->force_hp_to_zero(ctx, target, owner);
    return EffectResult::kOk;
}

// ── 459 —— 附加对手防御值{0}%的百分比伤害（PERCENT_VALUE：值已算好、档位属百分比）──
EffectResult effect_459_def_scaling_pink(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core || !g_core->deal_pink_damage) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int pct = args.int_args[2];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || pct <= 0) {
        return EffectResult::kOk;
    }
    const int def =
        ctx->getPet(target).numericalProperties[NumericalPropertyIndex::DEFENSE];
    const int value = def * pct / 100;
    if (value <= 0) {
        return EffectResult::kOk;
    }
    g_core->deal_pink_damage(ctx, target, value, DamageKind::PERCENT_VALUE, owner);
    return EffectResult::kOk;
}

// ── 544 —— 解除自身的烧伤、冻伤、中毒状态（名单外如麻痹/睡眠必须留下）──
EffectResult effect_544_cure_triple(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 1 || !g_core || !g_core->cure_anomalies) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    const int triple[] = {static_cast<int>(AbnormalStatusId::Burn),
                          static_cast<int>(AbnormalStatusId::Frostbite),
                          static_cast<int>(AbnormalStatusId::Poison)};
    g_core->cure_anomalies(ctx, owner, triple, 3);
    return EffectResult::kOk;
}

// ── 806 的窗口节点：本时点是**对手**的行动结束、且对手这回合用了攻击技能 → 自身全属性+{1} ──
EffectResult effect_806_watch(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) return EffectResult::kOk;
    const int owner = args.int_args[0];
    // 断回合的那一击先消除窗口，再到行动后，不应再获强化。
    if (owner < 0 || owner > 1 || ctx->round_effect_valid_id[owner] != args.int_args[2])
        return EffectResult::kOk;
    if (executed_skill_this_round(ctx, 1 - owner) && executed_skill_is_attack(ctx, 1 - owner))
        all_stats_up(ctx, owner, args.int_args[1]);
    return EffectResult::kOk;
}

// ── 806 —— {0}回合内若对手使用攻击技能则使用后令自身全属性+{1} ──
EffectResult effect_806_window(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 4) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int rounds = args.int_args[2];
    const int boost = args.int_args[3];
    if (owner < 0 || owner > 1 || rounds <= 0) {
        return EffectResult::kOk;
    }
    // 词条313：起算、换下和消回合跟随施放者；敌方只持有本次行动的结算节点。
    limited_skill::during(ctx, owner, 806, EventType::EVENT_SKILL_USED, rounds,
        [owner, boost](BattleContext* c, const BattleEvent& ev) {
            if (ev.actor != 1 - owner) return;
            const State when = c->is_second_mover(ev.actor)
                ? State::BATTLE_SECOND_AFTER_ACTION : State::BATTLE_FIRST_AFTER_ACTION;
            Effect e(806, 0, ev.actor, 0,
                     EffectArgs(std::vector<int>{owner, boost, c->round_effect_valid_id[owner]}),
                     &effect_806_watch);
            auto node = std::make_unique<ContinuousEffect>(e, when, ev.actor, 1, c->roundCount);
            node->once_ = true;
            node->source_id_ = 806;
            c->register_skill_effect(when, ev.actor, std::move(node));
        });
    return EffectResult::kOk;
}

EffectResult effect_826_apply(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2 || !g_core
        || !g_core->attach_random_anomalies) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int count = args.int_args[1];
    g_core->attach_random_anomalies(ctx, 1 - owner, anomaly_pool_all(), count, 100, owner,
                                    ChanceSource::Skill);
    return EffectResult::kOk;
}

// ── 826 —— 当回合击败对手则下回合开始后随机附加{0}种异常状态 ──
EffectResult effect_826_window(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int count = args.int_args[2];
    if (owner < 0 || owner > 1 || count <= 0) {
        return EffectResult::kOk;
    }
    // 只观察本回合的真实击败。未击败就没有下回合可断的效果（17506、17509、17510）。
    limited_skill::watch(ctx, owner, 826, EventType::EVENT_OPPONENT_DEFEATED, WatcherScope::ON_STAGE, 1,
        [owner, count](BattleContext* battle, const BattleEvent& event) {
            if (event.actor != owner || event.target != 1 - owner) return false;
            register_next_rounds_effect(battle, State::BATTLE_ROUND_START, owner, 826, 1,
                                        {owner, count}, &effect_826_apply);
            return true;
        });
    return EffectResult::kOk;
}

// ── 859 —— 吸收对手能力提升，吸收成功减少对手1/{0}最大体力 ──
EffectResult effect_859_absorb_boosts(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core || !g_core->transfer_stat_boosts
        || !g_core->deal_pink_damage) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int denom = args.int_args[2];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || denom <= 0) {
        return EffectResult::kOk;
    }
    // 吸收走 transfer_stat_boosts 真原语（只搬正等级、对手免疫清除时失败）。
    if (g_core->transfer_stat_boosts(ctx, target, owner) <= 0) {
        return EffectResult::kOk;   // 吸收失败：不扣血
    }
    // "减少对手1/{denom}最大体力"：直接算 max/denom 的具体值走百分比档，
    // 避免 100/3 先截成 33% 的取整误差。
    const int value = max_hp_of(ctx, target) / denom;
    if (value > 0) {
        g_core->deal_pink_damage(ctx, target, value, DamageKind::PERCENT_VALUE, owner);
    }
    return EffectResult::kOk;
}

// ── 894 —— 吸取对手{0}点体力，体力低于对手时吸取效果翻倍 ──
EffectResult effect_894_drain(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core || !g_core->deal_pink_damage
        || !g_core->heal_amount) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int amount = args.int_args[2];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || amount <= 0) {
        return EffectResult::kOk;
    }
    int drain = amount;
    if (ctx->getPet(owner).hp < ctx->getPet(target).hp) {
        drain *= 2;   // 体力低于对手 → 翻倍
    }
    (void)absorb_hp::take(ctx, owner, target, drain, DamageKind::FIXED);
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(402, effect_402_second_mover_extra);
SKILL_EFFECT(456, effect_456_low_hp_execute);
SKILL_EFFECT(459, effect_459_def_scaling_pink);
SKILL_EFFECT(544, effect_544_cure_triple);
SKILL_EFFECT(806, effect_806_window);
SKILL_EFFECT(826, effect_826_window);
SKILL_EFFECT(859, effect_859_absorb_boosts);
SKILL_EFFECT(894, effect_894_drain);
