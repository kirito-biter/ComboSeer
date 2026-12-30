#include "use_window.h"
#include <utils/sbs_rand.h>
// 混沌地王莱茵哈特（神谕 3516）技能组（精灵王线批 A，2026-09-24）
//
// 官方效果文本 = effect_info 表。本组效果 id：
//   605  地面撕裂：自身体力{0}对手时附加{1}值{2}%的百分比伤害
//   1052 大地腐蚀：消除对手能力提升状态，消除成功则令自身全属性+{0}
//   1087 无间地狱：反转自身能力下降状态，反转成功则对手下{0}回合技能无效
//   1128 王·昏天灭地：击败对手则令对手下{0}次使用的攻击技能无效
//   1280 混沌焦土断：附加自身当前体力值{0}%的百分比伤害，每次使用增加{1}%，最高{2}%
//   1281 王·昏天灭地：消耗自身所有护盾值并造成等量固定伤害，>300 则额外附加自身最大体力
//        1/3 百分比伤害，≤300 且 >0 则恢复自身最大体力 1/3 并造成等量百分比伤害
//   1626 王·天乖陆离：后出手时将当回合护盾所承受的伤害值以百分比伤害{0}%反弹给对手
//   1752 无间地狱：获得{0}点护盾，护盾消失时吸取对手{1}点体力且令对手随机{2}个技能 PP 归零
//   1803 溃灭坤舆：技能无效时，恢复自身最大体力的 1/3 且对手 2 回合内属性技能命中效果失效，
//        自身体力低于 1/2 时恢复效果翻倍，自身体力高于 1/2 时失效回合+1
//   2318 王·天乖陆离：消耗自身的全部护盾并附加消耗量 100% 的百分比伤害，每消耗 400 点附加的
//        伤害额外提升 40 点，以此法消耗的护盾视为被击破
//   2319 王·伏尸沓岳：附加自身双防之和{0}%的百分比伤害，对手每有1只留魂之蛊额外附加{1}%，
//        对手未受到百分比伤害时自身获得1层封邪之嶂且每有1层封邪之嶂为对手种下1只留魂之蛊
//   2320 冥府真诰：{0}回合内每回合使用技能令对手{1}，未触发则对手下{7}回合攻击技能无效
//
// 时点：605/1082 型伤害后判定的走 AFTER_ACTION（skills.cpp 已收录 605 的 case）；
// 1087/1221 反转族按内核口径挂伤害结算后（521/1221 同款——本组统一 AFTER_ACTION）。
#include "foe_bound.h"
#include "common.h"
#include "../absorb.h"
#include "official_levels.h"
#include "limited_skill.h"
#include "../diwang_runtime.h"

#include <any>

namespace {

// 最大体力（oracle_skills.cpp 同款就地实现）
int diwang_max_hp(const ElfPet& pet) {
    int max_hp = pet.numericalBase[NumericalPropertyIndex::HP];
    if (max_hp <= 0) {
        max_hp = pet.numericalProperties[NumericalPropertyIndex::HP];
    }
    if (max_hp <= 0) {
        max_hp = pet.hp;
    }
    return max_hp;
}

// ── 605 —— 自身体力{0}(1=低于 2=高于)对手时附加{1}值{2}%百分比伤害（伤害落地后）──
EffectResult effect_605_hp_compare_pink(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 5) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int cmp = args.int_args[2];      // 1=低于 2=高于
    const int base = args.int_args[3];     // {1}值：1=最大体力
    const int pct = args.int_args[4];
    ElfPet& me = ctx->getPet(owner);
    ElfPet& opp = ctx->getPet(1 - owner);
    const bool lower = me.hp < opp.hp;
    if ((cmp == 1 && !lower) || (cmp == 2 && lower)) {
        return EffectResult::kOk;
    }
    if (g_core && g_core->deal_pink_damage) {
        const int amount = diwang_max_hp(me) * pct / 100;
        g_core->deal_pink_damage(ctx, target, amount, DamageKind::PERCENT_VALUE, owner);
    }
    (void)base;
    return EffectResult::kOk;
}

// ── 1052 —— 消除对手能力提升，成功则自身全属性+{0} ──
EffectResult effect_1052_clear_then_buff(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int delta = args.int_args[2];
    if (!g_core->clear_stat_boosts) {
        return EffectResult::kOk;
    }
    // 带归因变体（K4）：混地魂印"能力提升被消除、吸取"监听按 target 归边。
    const int cleared = g_core->clear_stat_boosts_as
                            ? g_core->clear_stat_boosts_as(ctx, target, owner)
                            : g_core->clear_stat_boosts(ctx, target);
    if (cleared > 0 && g_core->stat_change) {
        all_stats_up(ctx, owner, delta);
    }
    return EffectResult::kOk;
}

// ── 1087 —— 反转自身能力下降，成功则对手下{0}回合技能无效（1221 反转族，伤害结算后）──
EffectResult effect_1087_reverse_then_invalid(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int rounds = args.int_args[2];
    if (!g_core->stat_reversal
        || g_core->stat_reversal(ctx, owner) != StatReversalResult::REVERSED) {
        return EffectResult::kOk;
    }
    // 术语三 L270、303。龙威使两类技能均无效，属性招也可触发未命中补偿。
    ctx->grant_skill_invalid(owner, target, ctx->on_stage[owner], 1087, SealKind::SEAL_ALL,
                             0, rounds, false, EffectScope::ON_STAGE, EffectWindowKind::NextRounds);
    return EffectResult::kOk;
}

// ── 1128 —— 击败对手则令对手下{0}次使用的攻击技能无效 ──
// 「击败对手时」才判，行动结束时的附加伤害补刀也算。
EffectResult defeat_seal_1128(BattleContext* ctx, const EffectArgs& args) {
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    if (ctx->getPet(target).hp > 0) {
        return EffectResult::kOk;   // 未击败
    }
    g_core->seal_skill(ctx, owner, target, /*effect_id=*/1128, /*attribute=*/false,
                       /*attack=*/true, args.int_args[2], /*duration_rounds=*/0,
                       /*penetrable=*/false, /*source_slot=*/ctx->on_stage[owner],
                       EffectScope::ON_STAGE, /*hit_invalid=*/true, /*chance_pct=*/100,
                       /*consumed_when_pierced=*/false);
    return EffectResult::kOk;
}
EffectResult effect_1128_defeat_seal(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core) {
        return EffectResult::kOk;
    }
    register_round_effect(ctx, State::BATTLE_OPPONENT_DEFEAT_STATUS, args.int_args[0], 1128, 1,
                          std::vector<int>(args.int_args, args.int_args + 3), &defeat_seal_1128);
    return EffectResult::kOk;
}

// ── 1280 —— 当前体力{0}%百分比伤害，每次+{1}%，最高{2}%（连用，伤害落地后）──
EffectResult effect_1280_scaling_current_hp(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 5) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int base_pct = args.int_args[2];
    const int step = args.int_args[3];
    const int cap_pct = args.int_args[4];
    auto& store = ctx->getPet(owner).soulmark_storage;
    const int key = 1280000 + owner;
    const int uses = store.count(key) ? any_int_or(store[key]) : 0;
    store[key] = uses + 1;
    int pct = base_pct + step * uses;
    if (pct > cap_pct) {
        pct = cap_pct;
    }
    if (g_core && g_core->deal_pink_damage) {
        ElfPet& me = ctx->getPet(owner);
        g_core->deal_pink_damage(ctx, target, me.hp * pct / 100, DamageKind::PERCENT_VALUE,
                                 owner);
    }
    return EffectResult::kOk;
}

// ── 1281 —— 消耗所有护盾并造成等量固伤；>300 追加 max/3 百分比；≤300>0 回 1/3 + 等量百分比 ──
EffectResult effect_1281_explode_shield(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2 || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    ElfPet& me = ctx->getPet(owner);
    const int total = me.shield_bank_.total();
    if (total <= 0 || !g_core->consume_shield) {
        return EffectResult::kOk;
    }
    int broken = 0;
    g_core->consume_shield(ctx, owner, total, &broken);   // "视为被击破"→破盾事件喂魂印①
    if (g_core->fixed_damage) {
        g_core->fixed_damage(ctx, target, total);
    }
    const int max_hp = diwang_max_hp(me);
    if (total > 300) {
        if (g_core->deal_pink_damage) {
            g_core->deal_pink_damage(ctx, target, max_hp / 3, DamageKind::PERCENT_VALUE, owner);
        }
    } else if (total > 0) {
        if (g_core->heal_amount) {
            g_core->heal_amount(ctx, owner, max_hp / 3);
        }
        if (g_core->deal_pink_damage) {
            g_core->deal_pink_damage(ctx, target, max_hp / 3, DamageKind::PERCENT_VALUE, owner);
        }
    }
    return EffectResult::kOk;
}

// ── 1626 —— 后出手时把当回合护盾承受的伤害按{0}%以百分比伤害反弹（伤害落地后）──
EffectResult effect_1626_reflect_absorbed(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int pct = args.int_args[2];
    if (!ctx->is_second_mover(owner)) {
        return EffectResult::kOk;   // 后出手限定
    }
    const int absorbed = ctx->ws.shield_damage_absorbed[owner][ctx->on_stage[owner]];
    if (absorbed > 0 && g_core && g_core->deal_pink_damage) {
        g_core->deal_pink_damage(ctx, target, absorbed * pct / 100, DamageKind::PERCENT_VALUE, owner);
    }
    return EffectResult::kOk;
}

// ── 1752 —— 获得护盾；消失时吸取对手{1}点体力 + 随机{2}个技能 PP 归零 ──
EffectResult effect_1752_shield_drain_deathrattle(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 5 || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int shield = args.int_args[2];
    const int drain = args.int_args[3];
    const int slots = args.int_args[4];
    if (shield <= 0) {
        return EffectResult::kOk;
    }
    const int source = 1752000 + owner;
    auto& bank = ctx->getPet(owner).shield_bank_;
    // 混沌地王四路盾（124816_06 T21–27）：同一笔无间地狱刷新，保留原破盾回调。
    if (ctx->getPet(owner).soulMark.id == 2411 && bank.quantity_of(source) > 0) {
        bank.refresh_source(source, shield);
        return EffectResult::kOk;
    }
    bank.add(/*priority=*/0, shield, source, /*duration=*/0);
    limited_skill::watch(ctx, owner, 1752, EventType::EVENT_SHIELD_BROKEN,
        WatcherScope::ON_STAGE, 0,
        [owner, drain, slots, source](BattleContext* wctx, const BattleEvent& ev) {
            if (ev.target != owner) return false;
            if (!wctx || !g_core || !g_core->fixed_damage || !g_core->pp_zero_slot) {
                return false;
            }
            ElfPet& me = wctx->getPet(owner);
            if (me.shield_bank_.quantity_of(source) > 0 && me.shield_bank_.total() > 0) {
                return false;   // 还有盾在（含这笔没破）——粗守卫，见交接文档
            }
            (void)absorb_hp::take(wctx, owner, 1 - owner, drain, DamageKind::FIXED);
            // 随机 {slots} 个技能 PP 归零（打乱槽序取前 slots 个）
            int idx[5] = {0, 1, 2, 3, 4};
            for (int i = 4; i > 0; --i) {
                const int j = choose_skill_range(*wctx, 1752, 0, owner, 1 - owner, 0, i);
                const int t = idx[i];
                idx[i] = idx[j];
                idx[j] = t;
            }
            for (int i = 0; i < slots && i < 5; ++i) {
                g_core->pp_zero_slot(wctx, 1 - owner, idx[i], /*actor=*/owner);
            }
            return true;
        });
    return EffectResult::kOk;
}

// 1803：由技能无效分支直接执行，只结算本次技能，各载体共用。
EffectResult effect_1803_on_invalid(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 1 || !g_core ||
        !g_core->heal_amount) return EffectResult::kOk;
    const int owner = args.int_args[0];
    ElfPet& me = ctx->getPet(owner);
    const int max_hp = diwang_max_hp(me);
    int heal = max_hp / 3;
    int rounds = 2;
    if (2LL * me.hp < max_hp) {
        heal *= 2;          // 低于 1/2：恢复翻倍
    } else if (2LL * me.hp > max_hp) {
        rounds += 1;        // 高于 1/2：失效回合 +1
    }
    g_core->heal_amount(ctx, owner, heal);
    foe_bound::seal(ctx, owner, 1803, SealKind::SEAL_ATTRIBUTE_HIT, rounds, /*penetrable=*/false,
                    ctx->round_effect_start_round(owner, rounds));   // 绑对手
    return EffectResult::kOk;
}

// ── 2318 —— 消耗全部护盾 → 消耗量 100% 百分比伤害，每 400 点额外 +40（视为被击破）──
EffectResult effect_2318_explode_shield(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2 || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    ElfPet& me = ctx->getPet(owner);
    const int total = me.shield_bank_.total();
    if (total <= 0 || !g_core->consume_shield || !g_core->deal_pink_damage) {
        return EffectResult::kOk;
    }
    int broken = 0;
    g_core->consume_shield(ctx, owner, total, &broken);
    const int bonus = total / 400 * 40;
    g_core->deal_pink_damage(ctx, target, total + bonus, DamageKind::PERCENT_VALUE, owner);
    return EffectResult::kOk;
}

// ── 2319 —— 第五：双防和{0}%百分比伤害；每蛊+{1}%；对手未受百分比伤害→+1嶂、每嶂种1蛊 ──
EffectResult effect_2319_fifth(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 4 || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int pct = args.int_args[2];
    const int per_gu = args.int_args[3];
    ElfPet& me = ctx->getPet(owner);
    const int def_sum = me.numericalBase[NumericalPropertyIndex::DEFENSE]
                      + me.numericalBase[NumericalPropertyIndex::SPECIAL_DEFENSE];
    const int opp = 1 - owner;
    const int gu = diwang_gu_count(ctx, opp);
    const int amount = def_sum * (pct + gu * per_gu) / 100;
    if (g_core->deal_pink_damage) {
        g_core->deal_pink_damage(ctx, target, amount, DamageKind::PERCENT_VALUE, owner);
    }
    // "对手未受到百分比伤害时"：本次之后仍未受 → +1 嶂；每层嶂种 1 蛊。
    if (ctx->resolvedPink.final <= 0) {
        diwang_add_zhang(ctx, owner);
        diwang_plant_gu(ctx, opp, diwang_pub_get(ctx->plugin_storage, kDiwangPubZhang + owner));
    }
    return EffectResult::kOk;
}

// ── 2320 窗口载荷：owner 行动后弱化尝试；未触发（免弱挡/已 -6 钳底）→ 补偿攻击无效 ──
// 口径（用户 2026-09-26 拍板；2026-10-25 按官方实测修订）：
//   · "未触发" = 弱化未落地 = 原语返回 **AT_FLOOR**（已 -6 钳底）或 **IMMUNE**（免弱挡）
//     ——2026-10-25 官战实测修订（灼眼焰华 2161 同族"未触发则补偿"，补偿以状态栏图标
//     呈现，用户实测对手 -6 也触发补偿）：AT_FLOOR 不再算触发；
//   · SUCCESS（含压到 -6 为止的部分生效）= 触发，不补偿；
//   · INVALID_PARAM（stat 越界等装配问题）仍不补；
//   · "每回合使用技能"是补偿的前置触发条件——没用技（嗑药/换宠/被控跳过）连弱化
//     都不发起，补偿自然不会触发。
// 弱化时点近似：官方"使用技能时"，实现为行动后桶统一结算（免弱票均为常驻，无回合内
// 时效场景；回合末判定对落地结果等价），记偏差。
EffectResult effect_2320_after_action(BattleContext* ctx, const EffectArgs& args) {
    // 载荷沿用绑定后的原始切片，末尾另存外窗起点。
    if (!ctx || !args.int_args || args.int_count < 11 || !g_core || !g_core->stat_drop
        || ctx->roundCount < args.int_args[10]) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    if (!used_skill_this_round(ctx, owner)) {
        return EffectResult::kOk;
    }
    bool attempted = false;
    bool landed = false;
    for (int i = 0; i < BattleContext::kAbilityLevelSlotCount; ++i) {
        const int delta = args.int_args[3 + i];
        if (delta == 0) continue;
        const int stat = official_levels::slot[i];
        if (delta < 0) {
            const auto r = g_core->stat_drop(ctx, target, stat, -delta, owner);
            attempted |= r != StatDropResult::INVALID_PARAM;
            landed |= r == StatDropResult::SUCCESS;
        } else if (g_core->stat_change) {
            const auto r = g_core->stat_change(ctx, target, stat, delta);
            attempted |= r != StatChangeResult::INVALID_PARAM;
            landed |= r == StatChangeResult::SUCCESS;
        }
    }
    // 整组一次判定。任一项成功（包括只降到 -6）就不补偿。
    if (!attempted || landed) return EffectResult::kOk;
    const int invalid_rounds = args.int_args[9];
    foe_bound::seal(ctx, owner, 2320, SealKind::SEAL_ATTACK, invalid_rounds, /*penetrable=*/false,
                    ctx->roundCount + 1);   // 补偿封攻绑对手；弱化窗口仍绑自身
    return EffectResult::kOk;
}

// ── 2320 —— 弹控：{0}回合内每回合使用技能令对手{1}，未触发→对手下{7}回合攻击无效 ──
// 29102、38020、29197 的 {1} 到 {6} 是六项有符号变化量，{7} 才是补偿回合。
EffectResult effect_2320_pill(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 10) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int rounds = args.int_args[2];          // {0}
    const int invalid_rounds = args.int_args[9];  // {7}
    if (owner < 0 || owner > 1 || target < 0 || target > 1
        || rounds <= 0 || invalid_rounds <= 0) {
        return EffectResult::kOk;
    }
    // 窗口条目挂 owner 侧 FIRST/SECOND 两个 AFTER_ACTION 桶（桶只在 mover 侧执行 →
    // 回调天然只在 owner 行动后触发；被控跳过时整桶跳过，天然不算"使用技能"）。
    // 使用当回合已有弱化机会，内层补偿仍从下回合开始。
    const int start = ctx->roundCount;
    std::vector<int> payload(args.int_args, args.int_args + 10);
    payload.push_back(start);
    register_window_from_now(ctx, State::BATTLE_FIRST_AFTER_ACTION, owner, 2320, rounds,
                          payload, &effect_2320_after_action);
    register_window_from_now(ctx, State::BATTLE_SECOND_AFTER_ACTION, owner, 2320, rounds,
                          payload, &effect_2320_after_action);
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(605, effect_605_hp_compare_pink);
SKILL_EFFECT(1052, effect_1052_clear_then_buff);
SKILL_EFFECT(1087, effect_1087_reverse_then_invalid);
SKILL_EFFECT(1128, effect_1128_defeat_seal);
SKILL_EFFECT(1280, effect_1280_scaling_current_hp);
SKILL_EFFECT(1281, effect_1281_explode_shield);
SKILL_EFFECT(1626, effect_1626_reflect_absorbed);
SKILL_EFFECT(1752, effect_1752_shield_drain_deathrattle);
SKILL_EFFECT(1803, effect_1803_on_invalid);
SKILL_EFFECT(2318, effect_2318_explode_shield);
SKILL_EFFECT(2319, effect_2319_fifth);
SKILL_EFFECT(2320, effect_2320_pill);
