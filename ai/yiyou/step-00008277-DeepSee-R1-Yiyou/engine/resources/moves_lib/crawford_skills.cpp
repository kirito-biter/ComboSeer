#include <utils/sbs_rand.h>
#include "foe_bound.h"
#include "add09_carrier.h"
// 克雷弗德 4644 技能组（协议四技 + 超越式/隔断式/歼灭式/调和式 + 通用模板族）
//
// 官方参数（moves.side_effect / effect_info，2026-09-20 查库）：
//   46   抵挡下{0}次对手的攻击            —— 隔断式·建构律(28724) [1]
//   1672 出手时若自身未满体力则吸取对手{0}点体力 —— 隔断式 [300]
//   2149 构造I：先出手时消除对手回合类效果 —— 协议I·激(37354)
//   954  若当前体力低于对手则先制+1        —— 协议I·激（选择期，core 路由）
//   1398 消除对手能力提升，成功则{0}%令对手{1}，未触发则{2}%令对手{3} —— 协议I [100,0,100,7]
//   1876 反馈自身能力下降，成功则令对手下{0}次使用的技能无效，失败则解除自身下降 —— 协议I [1]
//   2150 构造II：先出手时令对手下次攻击造成的伤害减少50% —— 协议II·限(28725)
//   1400 {0}回合内若自身回合类效果被消除则{1}%令对手{2} —— 协议II [3,100,0]
//   1475 {0}回合内自身受到的固定伤害和百分比伤害减少{1}% —— 协议II [3,60]
//   2151 构造III：先出手时此技能不会消耗PP值 —— 协议III·维(28726)
//   1397 全属性+{0}，自身体力低于1/{1}时强化效果翻倍 —— 协议III [1,2]
//   1892 {0}回合内每回合使用技能吸取对手{1}点体力，低于1/{2}翻倍，未受到固伤则+{3}真伤 —— [4,300,2,240]
//   1926 下{0}次攻击技能无视攻击免疫效果 —— 协议III [2]
//   937  命中后{0}%使对手{1}，未触发则对手下{2}回合先制-{3} —— 协议III [100,7,2,2]
//   2152 构造IV：先出手时造成的攻击伤害提升50% —— 协议IV·解(37357)
//   1747 消除对手回合类效果，成功则自身免疫下{0}次异常 —— 协议IV [1]
//   1600 {0}%令对手{1}，未触发则自身下{2}回合必暴，触发后{3}回合内对手主动切换则{4}%令登场者{5} —— [100,0,2,2,100,0]
//   1323 造成伤害的{0}%恢复自身体力，暴击则附加恢复量等量的百分比伤害 —— 协议IV [100]（AFTER_ACTION）
//   2153 此技能拥有本次在场生效过的所有构造效果（取消先出手条件）—— 超越式·变革律(37358)
//   2155 德莱赫默构造数低于2时先制-1并吸取对手最大体力1/3；≥2时无视自身下降与对手提升 —— 超越式
//   1156 击败对手则恢复自身全部体力和所有技能PP值 —— 超越式（BATTLE_AFTER_DEFEATING_OPPONENT）
//   1563 损失自身{0}体力给对手{1}固伤，不足{2}则全损且翻倍 —— 歼灭式·崩解律(37355) [150,300,150]
//   1122 使对手全属性-{0}，未触发则对手{1} —— 歼灭式 [1,0]
//   1444 威力随自身体力变化，越少越大 —— 歼灭式（线性口径：威力×(1+已损失体力比例)，用户 2026-09-20）
//   1419 消除双方能力提升，任一方成功则自身免疫下{0}次异常+对手随机{1}个技能PP归零 —— 调和式·进化律(37356) [1,2]
//   1574 附加自身攻速总和{0}%的百分比伤害，每次+{1}%，最高{2}% —— 调和式 [10,15,40]
//
// 关键口径（用户 2026-09-20 拍板）：
//   ★ 构造点亮 = 携带构造效果的技能**命中且效果生效**（SKILL_EFFECT HIT 分支天然满足）；
//     每次在场首次点亮授予德莱赫默，重复点亮无额外效果。
//   ★ 次数类减伤（抵挡/对手下次攻击-50%）**不响应属性技能**（官方已修复 B 站实测的
//     "被属性消耗"坑）：-50% 的撤只认 allowAttackDamagePipeline 的攻击（soul 侧 ATTACK_DAMAGE 节点）；
//     46 的抵挡走 DAMAGE 免伤票（属性直伤天然不消耗，skip_routine_block）。
//   ★ 954/2155 的先制部分在**选择期**生效：954 走 core 选择期路由（2000/610 同款）；
//     2155 的先制-1 由魂印侧 MOVE_RIGHT 节点处理（构造数只有魂印侧/发布槽知道）。
//   ★ 2155 的"无视自身下降/对手提升"= 伤害计算视图钳制（魂印侧 SKILL_EFFECT 钳、AFTER_ACTION 还原）。
//   ★ 1876 反馈：成功 = 镜像下降至少一项落到对手 + 解除自身；失败（免弱/无下降可反馈）
//     = 只解除自身下降，不封技能。
#include "common.h"
#include "feedback_reset.h"
#include "ramp_uses.h"
#include "use_window.h"
#include "../absorb.h"
#include "limited_skill.h"
#include "../crawford_runtime.h"

namespace {

// ⚠️ 与 soul_lib/crawford_deleermo_4644.cpp 同一注册键（effect_icon.effect_id = 2231）。
constexpr int kMark = 2231;
constexpr int kFifthSkillId = 37358;   // 超越式·变革律（魂印侧先制-1/视图钳制的判据）
constexpr int kParalysis = static_cast<int>(AbnormalStatusId::Paralysis);  // 麻痹 0

// ── 构造点亮（每次在场首次；bit0=I..bit3=IV）——SKILL_EFFECT HIT 分支即"命中且生效"──
// 位图存 ElfPet::on_stage_storage（"本次上场"槽，换宠由引擎清空 = 下场重置）。
void light_construct(BattleContext* ctx, int owner, int bit) {
    ElfPet& host = ctx->getPet(owner);
    const int cur = crawford_constructs(host);
    if (cur & bit) {
        return;
    }
    crawford_set_constructs(host, cur | bit);
}

// ── 构造载荷（2149~2152 的"构造效果"本体；2153 免条件复用）──
// 构造I：消除对手回合类效果（arg 条件"先出手"由调用方判，2153 无条件直调）。
void payload_break_rounds(BattleContext* ctx, int owner) {
    if (g_core && g_core->break_round_effects) {
        g_core->break_round_effects(ctx, 1 - owner);
    }
}

// 构造II：对手下次攻击伤害 -50%（持续到对手下一次攻击管线结算；属性技能不消耗）。
// 绑在对手身上（Fight Lab M2-1）：对手换下即失效，克雷离场仍在；没用掉时再次获得只覆盖。
// 对手攻击进伤害管线时并进通用加算减伤，算完撤掉并清旗；属性伤害不走减伤段，不消耗。
void payload_opp_next_attack_reduce(BattleContext* ctx, int owner) {
    auto& store = ctx->plugin_storage;
    crawford_pub_opp_reduce(store, owner, true);
    store[kCrawfordPubOppReduceBase + 100 + owner] = ctx->watcher_valid_id[1 - owner];
    if (store.count(kCrawfordPubOppReduceBase + 200 + owner)) {
        return;
    }
    store[kCrawfordPubOppReduceBase + 200 + owner] = 1;
    const auto pending = [owner](BattleContext* c, int bucket_owner) {
        return bucket_owner == owner && c->resolvedDamage.defenderId == owner
            && crawford_pub_opp_reduce(c->plugin_storage, owner)
            && std::any_cast<int>(c->plugin_storage[kCrawfordPubOppReduceBase + 100 + owner])
                   == c->watcher_valid_id[1 - owner];
    };
    ctx->register_damage_effect(DamagePhase::REDUCE_FLAT, owner, DamageEffectCategory::MITIGATE,
        [owner, pending](BattleContext* c, int bucket_owner) {
            if (pending(c, bucket_owner)) {
                c->ws.damage_reduce_add[owner][0] += 50;
            }
        }, EffectScope::TEAM, BattleCallbackCopy::Audited);
    // §5.1 保底已在减伤之前。必须等通用减伤合算后才撤这 50 点。
    ctx->register_damage_effect(DamagePhase::REDUCE_END, owner, DamageEffectCategory::MITIGATE,
        [owner, pending](BattleContext* c, int bucket_owner) {
            if (pending(c, bucket_owner)) {
                c->ws.damage_reduce_add[owner][0] -= 50;
                crawford_pub_opp_reduce(c->plugin_storage, owner, false);
            }
        }, EffectScope::TEAM, BattleCallbackCopy::Audited);
}

// 构造III：本技能不消耗 PP（ACTION_END 的 consume_selected_skill_pp 读该旗短路）。
void payload_pp_free(BattleContext* ctx, int owner) {
    ctx->ws.skill_pp_cost_consumed[owner] = true;
}

// 构造IV：造成的攻击伤害 +50%（通用增伤·加算；SKILL_EFFECT 写视图 → ATTACK_DAMAGE 生效）。
void payload_damage_amp(BattleContext* ctx, int owner) {
    ctx->ws.damage_add_pct[owner] += 50.0f;
}

// ════════════════════════ 通用模板族 ════════════════════════

// ── 46 —— 抵挡下{0}次对手的攻击 ──
// 免伤票（IMMUNE/DAMAGE，counts 型）：伤害管线 BLOCK 阶段消费——只响应**攻击红伤**，
// 属性直伤（skip_routine_block）与属性技能天然不消耗（用户 2026-09-20 口径）。
EffectResult effect_46_block_attacks(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int counts = args.int_args[2];
    if (owner < 0 || owner > 1 || counts <= 0) {
        return EffectResult::kOk;
    }
    ctx->rule_center_.grant_immune(
        owner, static_cast<int>(ImmunityType::DAMAGE), ~0ULL, /*anomaly_mask=*/0,
        /*duration_rounds=*/0, ctx->roundCount, /*source_id=*/0, /*soul=*/false,
        EffectScope::ON_STAGE, /*source_slot=*/-1, /*counts=*/counts,
        /*source_effect_id=*/46);
    return EffectResult::kOk;
}

// ── 1672 —— 出手时若自身未满体力则吸取对手{0}点体力 ──
EffectResult effect_1672_drain_flat(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core || !g_core->heal_amount) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int amount = args.int_args[2];
    if (owner < 0 || owner > 1 || amount <= 0) {
        return EffectResult::kOk;
    }
    ElfPet& self = ctx->getPet(owner);
    if (self.hp >= max_hp_of(ctx, owner)) {
        return EffectResult::kOk;   // 满体力不吸取
    }
    (void)g_core->drain_hp_amount(ctx, owner, 1-owner, amount);
    return EffectResult::kOk;
}

// ── 954 —— 若当前体力低于对手则先制+1（选择期；core 侧路由到 selection_effects_）──
EffectResult effect_954_low_hp_priority(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    if (owner < 0 || owner > 1 || target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    if (ctx->getPet(owner).hp < ctx->getPet(target).hp) {
        ctx->ws.preemptive_level[owner] += 1;
    }
    return EffectResult::kOk;
}

// ── 1398 —— 消强成功{0}%令对手{1}，未触发{2}%令对手{3} ──
EffectResult effect_1398_clear_boost_or_status(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 6) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int c1 = args.int_args[2];
    const int s1 = args.int_args[3];
    const int c2 = args.int_args[4];
    const int s2 = args.int_args[5];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || !g_core) {
        return EffectResult::kOk;
    }
    if (!g_core->clear_stat_boosts || !g_core->apply_anomaly_checked)
        return EffectResult::kOk;
    //
    if (g_core->clear_stat_boosts(ctx, target) <= 0) return EffectResult::kOk;
    const auto result = g_core->apply_anomaly_checked(
        ctx, target, s1, random_anomaly_duration(), owner, c1, ChanceSource::Skill);
    if (anomaly_triggered(result)) return EffectResult::kOk;
    (void)g_core->apply_anomaly_checked(
        ctx, target, s2, random_anomaly_duration(), owner, c2, ChanceSource::Skill);
    return EffectResult::kOk;
}

// ── 1876 —— 反馈自身能力下降：成功 = 镜像落到对手 + 封对手下{0}次技能（自己的下降重置）；失败 = 只解除 ──
EffectResult effect_1876_reflect_drops(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int times = args.int_args[2];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || times <= 0 || !g_core) {
        return EffectResult::kOk;
    }
    // 先拍快照再动手：clear_stat_drops 会把负等级清零。
    int neg_slots[6];
    int neg_count = 0;
    for (int i = 0; i < 6; ++i) {
        if (ctx->ability_levels[owner][i] < 0) {
            neg_slots[neg_count++] = i;
        }
    }
    if (neg_count == 0) {
        return EffectResult::kOk;   // 无下降可反馈 → 反馈失败（也无下降可解除）
    }
    if (!g_core->stat_drop || !g_core->clear_stat_drops) {
        return EffectResult::kOk;
    }
    bool mirrored = false;
    for (int i = 0; i < neg_count; ++i) {
        const StatDropResult r = g_core->stat_drop(ctx, target, neg_slots[i],
                                                   -ctx->ability_levels[owner][neg_slots[i]],
                                                   /*actor=*/owner);
        // 2026-10-25 口径：SUCCESS 才算反馈落地；AT_FLOOR（对手已 -6 钳底）与 IMMUNE
        // 都算未触发 → 不封技（官方实测灼眼焰华 2161 同族：对手 -6 也算未触发）。
        if (r == StatDropResult::SUCCESS) {
            mirrored = true;
        }
    }
    finish_drop_feedback(ctx, owner, mirrored);
    if (mirrored) {
        // "下{0}次使用的技能无效"：攻击/属性都封（SEAL_ALL），次数型。
        // 绑对手（2255 同款）：TEAM 让它不随施放方离场清掉，按被封者的登场和断回合版本作废。
        foe_bound::counted(ctx, owner, 1876, SealKind::SEAL_ALL, times, false);
    }
    return EffectResult::kOk;
}

// ── 1400 —— {0}回合内若自身回合类效果被消除则{1}%令对手{2} ──
EffectResult effect_1400_break_retaliate(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 5) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int rounds = args.int_args[2];
    const int chance = args.int_args[3];
    const int status = args.int_args[4];
    if (owner < 0 || owner > 1 || rounds <= 0 || !g_core
        || !g_core->apply_anomaly_checked) {
        return EffectResult::kOk;
    }
    limited_skill::during(ctx, owner, 1400, EventType::EVENT_BREAK, rounds,
        [owner, chance, status](BattleContext* c, const BattleEvent& ev) {
            if (ev.target == owner) {
                (void)g_core->apply_anomaly_checked(c, 1 - owner, status,
                                                    random_anomaly_duration(), owner, chance,
                                                    ChanceSource::Skill);
            }
        }, /*breakable=*/false);
    return EffectResult::kOk;
}

// ── 1475 —— {0}回合内受到的固伤和百分比伤害-{1}%（粉伤管线 REDUCE 阶段，窗口型）──
EffectResult effect_1475_pink_reduce(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 4) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int rounds = args.int_args[2];
    const int pct = args.int_args[3];
    if (owner < 0 || owner > 1 || rounds <= 0 || pct <= 0) {
        return EffectResult::kOk;
    }
    // 1475 只减自身受到的粉伤。换人时管线和生效期一起撤销，重施刷新。
    const int start = ctx->round_effect_start_round(owner, rounds);
    auto& stamp = ctx->getPet(owner).on_stage_storage[1475];
    const int generation = any_int_or(stamp) + 1;
    stamp = generation;
    const int epoch = ctx->round_effect_valid_id[owner];
    ctx->register_pink_damage_effect(
        PinkDamagePhase::REDUCE_EXTRA, owner,
        [owner, start, rounds, pct, epoch, generation](BattleContext* c, int side) {
            if (!c || side != owner || c->resolvedPink.target != owner
                || c->resolvedPink.final <= 0 || c->roundCount < start
                || c->roundCount >= start + rounds || c->round_effect_valid_id[owner] != epoch)
                return;
            const auto& state = c->getPet(owner).on_stage_storage;
            auto it = state.find(1475);
            if (it != state.end() && any_int_or(it->second) == generation)
                c->resolvedPink.final = c->resolvedPink.final * (100 - pct) / 100;
        }, EffectScope::ON_STAGE, BattleCallbackCopy::Audited);
    return EffectResult::kOk;
}

// ── 1397 —— 全属性+{0}，自身体力低于 1/{1} 时翻倍 ──
EffectResult effect_1397_all_stats(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 4) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int delta = args.int_args[2];
    const int denom = args.int_args[3];
    if (owner < 0 || owner > 1 || delta <= 0 || denom <= 0) {
        return EffectResult::kOk;
    }
    int boost = delta;
    if (ctx->getPet(owner).hp * denom < max_hp_of(ctx, owner)) {
        boost = delta * 2;   // 严格低于 1/denom
    }
    all_stats_up(ctx, owner, boost);
    return EffectResult::kOk;
}

// ── 1892 —— {0}回合内每回合使用技能吸取{1}点体力（低于1/{2}翻倍；未受到固伤+{3}真伤）──
// Tick Args = [owner, target, amount, denom, true_dmg]（window 体显式重排后传入）。
// "未受到固伤"= 结果口径：吸取前后体力没变（护罩全吸/免粉/锁血）即算，见 tick 内注释。
EffectResult effect_1892_tick(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 5 || !g_core || !g_core->deal_pink_damage) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int amount = args.int_args[2];
    const int denom = args.int_args[3];
    const int true_dmg = args.int_args[4];
    // 薇尔诗 M3-3：在攻击伤害前吸取，不能等红伤击倒封疗来源后再恢复。
    // 未中和被挡仍算用技，但 FSM 跳过 ATTACK_DAMAGE 桶，只在行动后补这一跳。
    if (!executed_skill_this_round(ctx, owner)) return EffectResult::kOk;
    const bool after = ctx->currentState == State::BATTLE_FIRST_AFTER_ACTION
                    || ctx->currentState == State::BATTLE_SECOND_AFTER_ACTION;
    if (after && ctx->ws.skill_resolution_flags[owner].allowAttackDamagePipeline)
        return EffectResult::kOk;
    int drain = amount;
    if (ctx->getPet(owner).hp * denom < max_hp_of(ctx, owner)) {
        drain *= 2;   // 自身体力低于 1/denom → 吸取翻倍
    }
    // 「未受到固定伤害」看伤害免疫的判定（术语一），护罩吃完不算免疫。
    const auto taken = absorb_hp::take(ctx, owner, target, drain, DamageKind::FIXED);
    if (taken.immune && true_dmg > 0 && ctx->getPet(target).hp > 0 && g_core->deal_true_damage) {
        g_core->deal_true_damage(ctx, target, true_dmg, owner);
    }
    return EffectResult::kOk;
}

EffectResult effect_1892_window(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 6) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int rounds = args.int_args[2];
    if (owner < 0 || owner > 1 || rounds <= 0) {
        return EffectResult::kOk;
    }
    // 显式重排 tick 参数（窗口体自己的 [2]=rounds 不进 tick）。
    const std::vector<int> tick_args{owner, args.int_args[1], args.int_args[3],
                                     args.int_args[4], args.int_args[5]};
    for (State st : {State::BATTLE_FIRST_ATTACK_DAMAGE, State::BATTLE_SECOND_ATTACK_DAMAGE,
                     State::BATTLE_FIRST_AFTER_ACTION, State::BATTLE_SECOND_AFTER_ACTION})
        register_window_from_now(ctx, st, owner, 1892, rounds, tick_args, &effect_1892_tick);
    return EffectResult::kOk;
}

// ── 1926 —— 下{0}次攻击技能无视攻击免疫效果（PENETRATE_ATTACK，次数型）──
EffectResult effect_1926_penetrate(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int counts = args.int_args[2];
    if (owner < 0 || owner > 1 || counts <= 0) {
        return EffectResult::kOk;
    }
    ctx->rule_center_.grant_penetrate(
        owner, RuleCategory::PENETRATE_ATTACK, /*target=*/owner, /*level=*/1,
        /*ignore_attack_immunity=*/true, /*ignore_damage_limit=*/false,
        /*counts=*/counts, /*rounds=*/0, ctx->roundCount,
        EffectScope::ON_STAGE, /*source_effect_id=*/1926);
    return EffectResult::kOk;
}

// ── 937 —— 命中后{0}%令对手{1}，未触发则对手下{2}回合先制-{3} ──
EffectResult effect_937_prio_tick(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int target = args.int_args[1];
    const int drop = args.int_args[2];
    if (target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    ctx->ws.preemptive_level[target] -= drop;
    return EffectResult::kOk;
}

EffectResult effect_937_hit_status(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 6) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int chance = args.int_args[2];
    const int status = args.int_args[3];
    const int rounds = args.int_args[4];
    const int prio_drop = args.int_args[5];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || !g_core
        || !g_core->apply_anomaly_checked) {
        return EffectResult::kOk;
    }
    const ApplyAnomalyResult r = g_core->apply_anomaly_checked(
        ctx, target, status, random_anomaly_duration(), owner, chance, ChanceSource::Skill);
    if (anomaly_triggered(r)) {
        return EffectResult::kOk;
    }
    if (rounds > 0 && prio_drop != 0) {
        // "下{2}回合"= NextRounds 窗口（本回合不算）；tick 在 MOVE_RIGHT（memset 后）扣先制。
        const std::vector<int> tick_args{owner, target, prio_drop};
        foe_bound::round(ctx, owner, State::BATTLE_FIRST_MOVE_RIGHT, 937, rounds,
                         ctx->roundCount + 1, tick_args, &effect_937_prio_tick);   // 绑对手
    }
    return EffectResult::kOk;
}

// ── 1747 —— 消除对手回合类效果成功则自身免疫下{0}次异常 ──
EffectResult effect_1747_break_then_immune(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 3 || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int counts = args.int_args[2];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || counts <= 0) {
        return EffectResult::kOk;
    }
    if (!g_core->break_round_effects || g_core->break_round_effects(ctx, target) != BreakResult::SUCCESS) {
        return EffectResult::kOk;
    }
    ctx->rule_center_.grant_immune(
        owner, static_cast<int>(ImmunityType::ANOMALY), ~0ULL, /*anomaly_mask=*/0,
        /*duration_rounds=*/0, ctx->roundCount, /*source_id=*/0, /*soul=*/false,
        EffectScope::ON_STAGE, /*source_slot=*/-1, /*counts=*/counts,
        /*source_effect_id=*/1747);
    return EffectResult::kOk;
}

// ── 1600 —— {0}%令对手{1}；未触发则自身下{2}回合必暴；触发后{3}回合内对手主动切换则{4}%令登场者{5} ──
// 1600 换宠窗的"当回合开始后"落地节点（CHOOSE 换宠先于 ROUND_START，延到桶里掷点+申报）。
EffectResult effect_1600_switch_round_tick(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 4 || !g_core
        || !g_core->apply_anomaly_checked) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int chance = args.int_args[2];
    const int status = args.int_args[3];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || target == owner
        || ctx->getPet(target).hp <= 0) {
        return EffectResult::kOk;
    }
    (void)g_core->apply_anomaly_checked(ctx, target, status, random_anomaly_duration(),
                                        owner, chance, ChanceSource::Skill);
    return EffectResult::kOk;
}

EffectResult effect_1600_paralysis_chain(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 8) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int chance = args.int_args[2];
    const int status = args.int_args[3];
    const int crit_rounds = args.int_args[4];
    const int switch_rounds = args.int_args[5];
    const int sw_chance = args.int_args[6];
    const int sw_status = args.int_args[7];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || !g_core
        || !g_core->apply_anomaly_checked) {
        return EffectResult::kOk;
    }
    // {0}% 申报制（含异常概率改写闸门）+ 实际落地才叫"触发"。
    const ApplyAnomalyResult r = g_core->apply_anomaly_checked(
        ctx, target, status, random_anomaly_duration(), owner, chance, ChanceSource::Skill);
    const bool landed = anomaly_triggered(r);
    if (!landed) {
        // 未触发 → 自身下 crit_rounds 回合攻击必定致命一击（NextRounds 窗口，58 同款 must_crit）。
        if (crit_rounds > 0) {
            const std::vector<int> tick_args{owner, target};
            register_next_rounds_effect(ctx, State::BATTLE_ROUND_START, owner, 1600, crit_rounds,
                                        tick_args,
                                        [](BattleContext* c, const EffectArgs& a) -> EffectResult {
                                            if (!c || !a.int_args || a.int_count < 1) {
                                                return EffectResult::kOk;
                                            }
                                            c->ws.must_crit[a.int_args[0]] = true;
                                            return EffectResult::kOk;
                                        });
        }
        return EffectResult::kOk;
    }
    if (switch_rounds > 0) {
        // effect_des 313：“回合内”先手含当回合，后手顺延。主动换人后到轮初才施加。
        limited_skill::during(ctx, owner, 1600, EventType::EVENT_SWAP, switch_rounds,
            [owner, target, sw_chance, sw_status](BattleContext* c, const BattleEvent& ev) {
                if (ev.actor != target) return;
                register_round_effect(c, State::BATTLE_ROUND_START, owner, 1600, 1,
                                      {owner, target, sw_chance, sw_status},
                                      &effect_1600_switch_round_tick);
            });
    }
    return EffectResult::kOk;
}

// ── 1323 —— 造成伤害{0}%恢复自身体力；暴击则附加恢复量等量的百分比伤害（AFTER_ACTION）──
EffectResult effect_1323_damage_heal(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 3 || !g_core || !g_core->heal_amount) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int pct = args.int_args[2];
    if (owner < 0 || owner > 1 || pct <= 0) {
        return EffectResult::kOk;
    }
    const int dmg = ctx->resolvedDamage.final;
    if (dmg <= 0) {
        return EffectResult::kOk;
    }
    const int before = ctx->getPet(owner).hp;
    g_core->heal_amount(ctx, owner, dmg * pct / 100);
    const int healed = ctx->getPet(owner).hp - before;
    if (ctx->resolvedDamage.isCrit && healed > 0 && g_core->deal_pink_damage) {
        g_core->deal_pink_damage(ctx, target, healed, DamageKind::PERCENT_VALUE, owner);
    }
    return EffectResult::kOk;
}

// ── 1156 —— 击败对手则恢复自身全部体力和所有技能PP值 ──
// 只认本次击败，不把恢复留给以后击杀或换入的队友。
EffectResult effect_1156_full_restore(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 1) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1 || !g_core || !g_core->heal_amount) {
        return EffectResult::kOk;
    }
    // 同招先结算的吸取（如 2155）可能已把目标降至零，死亡事件不带最后一刀。
    const bool down = ctx->getPet(1 - owner).hp <= 0;
    limited_skill::watch(ctx, owner, 1156, EventType::EVENT_DEATH, WatcherScope::ON_STAGE, 1,
        [owner, down](BattleContext* c, const BattleEvent& ev) {
            if (ev.target != 1 - owner || (ev.actor != owner && !down)) return false;
            ElfPet& self = c->getPet(owner);
            const int max_hp = std::max(1, self.numericalBase[NumericalPropertyIndex::HP]);
            if (self.hp < max_hp) {
                g_core->heal_amount(c, owner, max_hp - self.hp);
            }
            for (Skills& s : self.skills) {
                if (s.pp >= 0) {
                    s.pp = s.maxPP;
                }
            }
            return true;
        });
    return EffectResult::kOk;
}

// ── 1563 —— 损失自身{0}体力给对手{1}固伤；不足{2}则全损且固伤翻倍 ──
EffectResult effect_1563_lose_hp_fixed(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 5 || !g_core || !g_core->fixed_damage) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int loss = args.int_args[2];
    const int fixed = args.int_args[3];
    const int thresh = args.int_args[4];
    if (owner < 0 || owner > 1 || target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    ElfPet& self = ctx->getPet(owner);
    if (self.hp < thresh) {
        const int dmg = fixed * 2;
        self.hp = 0;   // 损失全部体力
        g_core->fixed_damage(ctx, target, dmg);
    } else {
        self.hp -= loss;
        g_core->fixed_damage(ctx, target, fixed);
    }
    return EffectResult::kOk;
}

// ── 1122 —— 使对手全属性-{0}，未触发（全六槽未落地：免弱挡/已 -6 钳底）则对手{1} ──
// 2026-10-25 口径：SUCCESS 才算落地，AT_FLOOR（已 -6）与 IMMUNE 都计入"未触发"。
EffectResult effect_1122_all_drop_or_status(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 4 || !g_core || !g_core->stat_drop) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int amount = args.int_args[2];
    const int status = args.int_args[3];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || amount <= 0) {
        return EffectResult::kOk;
    }
    int blocked = 0;
    for (int i = 0; i < 6; ++i) {
        if (g_core->stat_drop(ctx, target, i, amount, /*actor=*/owner) != StatDropResult::SUCCESS) {
            ++blocked;
        }
    }
    if (blocked == 6 && g_core->apply_anomaly) {
        g_core->apply_anomaly(ctx, target, status, /*duration=*/-1, owner);
    }
    return EffectResult::kOk;
}

// ── 1444 —— 威力随自身体力变化（线性：威力 ×(1+已损失体力比例)，满血 130 / 空血 260）──
// SKILL_EFFECT 写威力视图 → ATTACK_DAMAGE 的"变威力"检查点按新威力重算（2501 同路）。
EffectResult effect_1444_power_by_hp(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 1) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    if (ctx->roundChoice[owner][0] != 1 /*SELECT_SKILL*/) {
        return EffectResult::kOk;
    }
    const int idx = ctx->roundChoice[owner][1];
    if (idx < 0 || idx >= static_cast<int>(ctx->getPet(owner).skills.size())) {
        return EffectResult::kOk;
    }
    const int base = ctx->getPet(owner).skills[static_cast<std::size_t>(idx)].power;
    const int max_hp = max_hp_of(ctx, owner);
    const int lost = max_hp - ctx->getPet(owner).hp;
    if (base <= 0 || lost <= 0) {
        return EffectResult::kOk;
    }
    ctx->ws.skill_power_view[owner] += base * lost / max_hp;
    return EffectResult::kOk;
}

// ── 1419 —— 消除双方能力提升，任一方成功则自身免疫下{0}次异常 + 对手随机{1}个技能PP归零 ──
EffectResult effect_1419_clear_both(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 4 || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int immune_counts = args.int_args[2];
    const int pp_count = args.int_args[3];
    if (owner < 0 || owner > 1 || target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    const int a = g_core->clear_stat_boosts ? g_core->clear_stat_boosts_as(ctx, owner, owner) : 0;
    const int b = g_core->clear_stat_boosts ? g_core->clear_stat_boosts(ctx, target) : 0;
    if (a <= 0 && b <= 0) {
        return EffectResult::kOk;   // 双方都没消掉 → 无后续
    }
    if (immune_counts > 0) {
        ctx->rule_center_.grant_immune(
            owner, static_cast<int>(ImmunityType::ANOMALY), ~0ULL, /*anomaly_mask=*/0,
            /*duration_rounds=*/0, ctx->roundCount, /*source_id=*/0, /*soul=*/false,
            EffectScope::ON_STAGE, /*source_slot=*/-1, /*counts=*/immune_counts,
            /*source_effect_id=*/1419);
    }
    if (pp_count > 0 && g_core->pp_reduce) {
        // 随机 {1} 个技能 PP 归零（不重复挑；pp==-1 无限 PP 不选）。
        ElfPet& opp = ctx->getPet(target);
        std::vector<int> candidates;
        for (std::size_t i = 0; i < opp.skills.size(); ++i) {
            if (opp.skills[i].pp > 0) {
                candidates.push_back(static_cast<int>(i));
            }
        }
        for (int n = 0; n < pp_count && !candidates.empty(); ++n) {
            const int pick = choose_skill_range(*ctx, 1419, 0, owner, target, 0, static_cast<int>(candidates.size()) - 1);
            (void)g_core->pp_zero_slot(ctx, target, candidates[pick], owner);
            candidates.erase(candidates.begin() + static_cast<std::ptrdiff_t>(pick));
        }
    }
    return EffectResult::kOk;
}

// ── 1574 —— 附加自身攻速总和{0}%的百分比伤害，每次使用+{1}%，最高{2}% ──
EffectResult effect_1574_scaling_pink(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 5 || !g_core || !g_core->deal_pink_damage) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int step = args.int_args[3];
    const int cap = args.int_args[4];
    if (owner < 0 || owner > 1 || target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    const int uses = any_int_or(ramp_count(ctx, owner, 1574));
    const int pct = std::min(cap, args.int_args[2] + std::max(0, uses - 1) * step);
    const int atk = ctx->ws.battle_attrs[owner][NumericalPropertyIndex::PHYSICAL_ATTACK];
    const int spd = ctx->ws.battle_attrs[owner][NumericalPropertyIndex::SPEED];
    const int amount = (atk + spd) * pct / 100;
    if (amount > 0) {
        g_core->deal_pink_damage(ctx, target, amount, DamageKind::PERCENT_VALUE, owner);
    }
    const int next = std::min(cap, pct + step);
    // 兼容旧面板的最近一次施放快照，结算只读该精灵本招的进度。
    crawford_moves_rt(ctx->plugin_storage, owner).tune_1574_pct = next;
    return EffectResult::kOk;
}

// ════════════════════════ 克雷弗德专属构造族 ════════════════════════

// ── 2149 —— 构造I：先出手时消除对手回合类效果 ──
EffectResult effect_2149_construct1(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 1) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    if (!ctx->is_second_mover(owner)) {
        light_construct(ctx, owner, 1);
        payload_break_rounds(ctx, owner);
    }
    return EffectResult::kOk;
}

// ── 2150 —— 构造II：先出手时令对手下次攻击造成的伤害减少50% ──
EffectResult effect_2150_construct2(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 1) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    if (!ctx->is_second_mover(owner)) {
        light_construct(ctx, owner, 2);
        payload_opp_next_attack_reduce(ctx, owner);
    }
    return EffectResult::kOk;
}

// ── 2151 —— 构造III：先出手时此技能不会消耗PP值 ──
EffectResult effect_2151_construct3(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 1) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    if (!ctx->is_second_mover(owner)) {
        light_construct(ctx, owner, 4);
        payload_pp_free(ctx, owner);
    }
    return EffectResult::kOk;
}

// ── 2152 —— 构造IV：先出手时造成的攻击伤害提升50% ──
EffectResult effect_2152_construct4(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 1) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    if (!ctx->is_second_mover(owner)) {
        light_construct(ctx, owner, 8);
        payload_damage_amp(ctx, owner);
    }
    return EffectResult::kOk;
}

// ── 2153 —— 超越式：拥有本次在场生效过的所有构造效果（取消"先出手"条件）──
// ★ 只复读**已点亮**的构造（用户 2026-09-20：注意检查对应构造有没有被点亮）。
EffectResult effect_2153_copy_constructs(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 1) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    const int lit = crawford_constructs(ctx->getPet(owner));
    if (lit & 1) {
        payload_break_rounds(ctx, owner);
    }
    if (lit & 2) {
        payload_opp_next_attack_reduce(ctx, owner);
    }
    if (lit & 4) {
        payload_pp_free(ctx, owner);
    }
    if (lit & 8) {
        payload_damage_amp(ctx, owner);
    }
    return EffectResult::kOk;
}

// ── 2154 —— 令德莱赫默进行一次额外行动（幂等声明，FSM 在 EXTRA_ACTION 时点消费）──
EffectResult effect_2154_deleermo_action(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 1) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    ctx->declare_extra_action(owner);
    return EffectResult::kOk;
}

// ── 2155 —— 超越式条件分叉（执行期半边；先制-1 与视图钳制在魂印侧节点）──
// 构造数<2：吸取对手最大体力的1/3。≥2 的"无视下降/提升"由魂印侧在 SKILL_EFFECT 钳视图。
EffectResult effect_2155_fifth_conditional(BattleContext* ctx, const EffectArgs& args) {
    if (!args.int_args || args.int_count < 1) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    if (owner < 0 || owner > 1 || target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    const int count = crawford_count_constructs(crawford_constructs(ctx->getPet(owner)));
    if (count < 2 && g_core && g_core->drain_hp) {
        g_core->drain_hp(ctx, owner, target, /*fraction_denom=*/3);
    }
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(46, effect_46_block_attacks);
SKILL_EFFECT(1672, effect_1672_drain_flat);
SKILL_EFFECT(954, effect_954_low_hp_priority);
SKILL_EFFECT(1398, effect_1398_clear_boost_or_status);
SKILL_EFFECT(1876, effect_1876_reflect_drops);
SKILL_EFFECT(1400, effect_1400_break_retaliate);
SKILL_EFFECT(1475, effect_1475_pink_reduce);
SKILL_EFFECT(1397, effect_1397_all_stats);
SKILL_EFFECT(1892, effect_1892_window);
SKILL_EFFECT(1926, effect_1926_penetrate);
SKILL_EFFECT(937, effect_937_hit_status);
SKILL_EFFECT(1747, effect_1747_break_then_immune);
SKILL_EFFECT(1600, effect_1600_paralysis_chain);
SKILL_EFFECT(1323, effect_1323_damage_heal);
SKILL_EFFECT(1156, effect_1156_full_restore);
SKILL_EFFECT(1563, effect_1563_lose_hp_fixed);
SKILL_EFFECT(1122, effect_1122_all_drop_or_status);
SKILL_EFFECT(1444, effect_1444_power_by_hp);
SKILL_EFFECT(1419, effect_1419_clear_both);
CARRY_EFFECT(1574, watch_ramp_uses)
SKILL_EFFECT(1574, effect_1574_scaling_pink);
SKILL_EFFECT(2149, effect_2149_construct1);
SKILL_EFFECT(2150, effect_2150_construct2);
SKILL_EFFECT(2151, effect_2151_construct3);
SKILL_EFFECT(2152, effect_2152_construct4);
SKILL_EFFECT(2153, effect_2153_copy_constructs);
SKILL_EFFECT(2154, effect_2154_deleermo_action);
SKILL_EFFECT(2155, effect_2155_fifth_conditional);
