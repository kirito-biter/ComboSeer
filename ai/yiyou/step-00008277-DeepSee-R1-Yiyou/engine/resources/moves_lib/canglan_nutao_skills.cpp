// 怒涛·沧岚（神谕 3740）技能组（精灵王线批 A，2026-09-24）
//
// 官方效果文本 = effect_info 表（args_num 为参数个数）。本组效果 id：
//   581  奔流浪涌(140)：属性相同时，额外附加{0}点固定伤害
//   901  沧海永存：消除对手回合类效果，消除成功则{0}（6 参条件族）
//   1019 上善若水：造成的攻击伤害若高于{0}则令对手{1}回合内使用的属性技能无效
//   1082 上善若水：造成的伤害低于{0}则附加自身最大体力{1}%的百分比伤害
//   1155 止戈龙吟式连用族：附加自身最大体力值{0}%的百分比伤害，连续使用每次增加{1}%，最高{2}%
//   1194 浮生若梦：反转自身能力下降状态，反转成功则自身{0}回合内免疫能力下降状态
//   1232 王·澥宇浮岚：反转自身能力下降状态，反转成功则附加给对手等同的能力下降状态
//   1326 浮生若梦：全属性+{0}，自身处于护盾状态时强化效果翻倍
//   1399 王·洛水惊鸿：消除对手回合类效果，消除成功则对手{0}，未触发则自身免疫下{1}次受到的异常状态
//   1751 沧海永存式：获得{0}点护盾，护盾消失时对对手造成{1}点固定伤害且有{2}%概率使对手{3}
//   2117 王·浩露倾天：将对手所处的{0}转化为{1}
//   2262 水月幽溟：对手的蚀砚之泪数量高于自身的永恒之水时获得等同于对手蚀砚之泪数量的永恒之水
//   2263 王·澥宇浮岚：消耗自身的护盾值，每消耗{0}点附加给对手2回合的冻伤与1滴蚀砚之泪
//   2264 王·浩露倾天：附加自身最大体力{0}%的百分比伤害，自身每有1道永恒之水将其中的1/8
//        从百分比伤害改为真实伤害，对手每有1滴蚀砚之泪将其中的1/4从附加改为吸取
//
// 时点选择：默认 BATTLE_FIRST_SKILL_EFFECT（skills.cpp effect_register_state 缺省），
// 伤害结算后才能判定的（1019/1082）走 AFTER_ACTION —— 需要内核 switch 收录（已加）。
#include "foe_bound.h"
#include "common.h"
#include "../absorb.h"
#include "add09_carrier.h"
#include "add07_shields.h"
#include "limited_skill.h"
#include "../nutao_runtime.h"

#include <any>

namespace {

// 最大体力（本体优先逐级回退；oracle_skills.cpp 同款就地实现）
int nutao_max_hp(const ElfPet& pet) {
    int max_hp = pet.numericalBase[NumericalPropertyIndex::HP];
    if (max_hp <= 0) {
        max_hp = pet.numericalProperties[NumericalPropertyIndex::HP];
    }
    if (max_hp <= 0) {
        max_hp = pet.hp;
    }
    return max_hp;
}

// ── 581 —— 属性相同时额外附加固定伤害（攻击技能，攻击结算后判同系）──
EffectResult effect_581_same_element(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int amount = args.int_args[2];
    if (owner < 0 || owner > 1 || amount <= 0) {
        return EffectResult::kOk;
    }
    ElfPet& atk_pet = ctx->getPet(owner);
    ElfPet& def_pet = ctx->getPet(1 - owner);
    // "属性相同" = 攻击技能系别与防御方系别一致（双系任一命中即算同）。
    const int skill_elem = ctx->ws.skill_element_view[owner][0];
    const bool same = skill_elem == def_pet.elementalAttributes[0]
                   || skill_elem == def_pet.elementalAttributes[1];
    if (same && g_core && g_core->fixed_damage) {
        g_core->fixed_damage(ctx, target, amount);
    }
    return EffectResult::kOk;
}

// ── 901 —— 消除对手回合类效果，消除成功则{0}（六参=官方能力序六项变化）──
// 官方序 0攻/1防/2特攻/3特防/4速/5命中 → 引擎槽 0攻/1特攻/2防/3特防/4速/5命中。
EffectResult effect_901_break_then(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 8) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    if (!g_core || !g_core->break_round_effects) {
        return EffectResult::kOk;
    }
    const BreakResult br = g_core->break_round_effects(ctx, target);
    if (br != BreakResult::SUCCESS) {
        return EffectResult::kOk;
    }
    // 901 六参 = 消除成功后自身的六项能力等级变化（官方语义序，须换到引擎槽）。
    // 不是异常 id/回合；0 表示该项不变。
    static constexpr int kOfficialToEngine[6] = {0, 2, 1, 3, 4, 5};
    for (int i = 0; i < 6; ++i) {
        const int delta = args.int_args[2 + i];
        if (delta == 0) {
            continue;
        }
        const int slot = kOfficialToEngine[i];
        if (delta > 0) {
            if (g_core->stat_change) {
                g_core->stat_change(ctx, owner, slot, delta);
            }
        } else if (g_core->stat_drop) {
            (void)g_core->stat_drop(ctx, owner, slot, -delta, owner);
        }
    }
    return EffectResult::kOk;
}

// ── 1019 —— 攻击伤害高于{0}：对手{1}回合内使用的属性技能无效（伤害落地后判）──
EffectResult effect_1019_high_damage_seal(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 4) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int threshold = args.int_args[2];
    const int rounds = args.int_args[3];
    if (ctx->resolvedDamage.attackerId != owner || ctx->resolvedDamage.final <= threshold) {
        return EffectResult::kOk;
    }
    if (g_core && g_core->seal_skill) {
        // effect_info 1019 是属性技能无效，触发无效补偿。
        foe_bound::in_rounds(ctx, owner, 1019, SealKind::SEAL_ATTRIBUTE, rounds, false);
    }
    return EffectResult::kOk;
}

// ── 1082 —— 造成的伤害低于{0}：附加自身最大体力{1}%百分比伤害（伤害落地后判）──
EffectResult settle_1082_low_damage_pink(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 4) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int threshold = args.int_args[2];
    const int pct = args.int_args[3];
    if (ctx->resolvedDamage.final >= threshold) {   // 打出去的伤害（含永恒之水等增伤），与 1019、1256 同口径
        return EffectResult::kOk;
    }
    if (g_core && g_core->deal_pink_damage) {
        const int max_hp = nutao_max_hp(ctx->getPet(owner));
        g_core->deal_pink_damage(ctx, target, max_hp * pct / 100, DamageKind::PERCENT_VALUE, owner);
    }
    return EffectResult::kOk;
}

// 红伤结算后才比较门槛。
EffectResult effect_1082_low_damage_pink(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 4)
        return EffectResult::kOk;
    const int side = args.int_args[0];
    const State st = ctx->is_second_mover(side) ? State::BATTLE_SECOND_AFTER_ACTION
                                                : State::BATTLE_FIRST_AFTER_ACTION;
    Effect e(1082, 0, side, -1, args, &settle_1082_low_damage_pink);
    auto ce = std::make_unique<ContinuousEffect>(e, st, side, 1, ctx->roundCount);
    ce->source_id_ = 1082;
    ctx->register_skill_effect(st, side, std::move(ce));
    return EffectResult::kOk;
}

// ── 1155 —— 连用增幅族：附加最大体力{0}%百分比伤害，每次+{1}%，最高{2}%（王·洛水惊鸿 等）──
EffectResult effect_1155_scaling_pink(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 5) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int base_pct = args.int_args[2];
    const int step = args.int_args[3];
    const int cap_pct = args.int_args[4];
    const int slot = ctx->executing_skill_slot(owner);
    if (slot < 0 || slot >= 5) return EffectResult::kOk;
    auto& store = ctx->getPet(owner).soulmark_storage;
    const int key = 1155000 + 2 * slot;
    const int seq = ctx->skill_use_seq[owner];
    const int uses = store.count(key+1) && any_int_or(store[key+1]) + 1 == seq
        ? any_int_or(store[key]) : 0;
    store[key+1] = seq;
    store[key] = uses + 1;
    int pct = base_pct + step * uses;   // 本次为第 uses+1 次 → 增幅按已用次数
    if (pct > cap_pct) {
        pct = cap_pct;
    }
    if (pct > 0 && g_core && g_core->deal_pink_damage) {
        const int max_hp = nutao_max_hp(ctx->getPet(owner));
        g_core->deal_pink_damage(ctx, target, max_hp * pct / 100, DamageKind::PERCENT_VALUE, owner);
    }
    return EffectResult::kOk;
}

// ── 1194 —— 反转自身能力下降，成功则{0}回合免能力下降（伤害结算后反转族）──
EffectResult effect_1194_reverse_then_immune(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int rounds = args.int_args[2];
    if (!g_core || !g_core->stat_reversal) {
        return EffectResult::kOk;
    }
    if (g_core->stat_reversal(ctx, owner) != StatReversalResult::REVERSED) {
        return EffectResult::kOk;
    }
    ctx->grant_immunity(owner, ImmunityType::STAT_DROP, coverage_all(),
                        /*anomaly_mask=*/0, rounds, /*source_id=*/0, /*soul_immunity=*/false,
                        EffectScope::ON_STAGE, /*counts=*/0, /*source_effect_id=*/1194);
    return EffectResult::kOk;
}

// ── 1232 —— 反转自身能力下降，成功则附加给对手等同的能力下降 ──
EffectResult effect_1232_reverse_mirror(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    if (!g_core || !g_core->stat_reversal) {
        return EffectResult::kOk;
    }
    // 先抄等级快照（负项），反转成功后逐项镜像给对手。
    int drops[6] = {0, 0, 0, 0, 0, 0};
    int* levels = ctx->ability_levels[owner];
    for (int i = 0; i < BattleContext::kAbilityLevelSlotCount && i < 6; ++i) {
        if (levels[i] < 0) {
            drops[i] = -levels[i];
        }
    }
    if (g_core->stat_reversal(ctx, owner) != StatReversalResult::REVERSED) {
        return EffectResult::kOk;
    }
    if (g_core->stat_drop) {
        for (int i = 0; i < BattleContext::kAbilityLevelSlotCount && i < 6; ++i) {
            if (drops[i] > 0) {
                g_core->stat_drop(ctx, target, i, drops[i], owner);
            }
        }
    }
    return EffectResult::kOk;
}

// ── 1326 —— 全属性+{0}，护盾状态时翻倍（强化技，choose 期数据驱动为先制前的选择效果）──
EffectResult effect_1326_buff_shield_double(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int delta = args.int_args[2];
    int boost = delta;
    if (ctx->getPet(owner).shield_bank_.total() > 0) {
        boost *= 2;
    }
    if (!g_core || !g_core->stat_change) {
        return EffectResult::kOk;
    }
    for (int stat = 0; stat < BattleContext::kAbilityLevelSlotCount; ++stat) {   // 全属性含命中
        g_core->stat_change(ctx, owner, stat, boost);
    }
    return EffectResult::kOk;
}

// ── 1399 —— 消回合成功→对手{0}；未触发→自身免疫下{1}次异常 ──
EffectResult effect_1399_break_or_immune(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 4) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    if (!g_core || !g_core->break_round_effects) {
        return EffectResult::kOk;
    }
    //
    if (g_core->break_round_effects(ctx, target) != BreakResult::SUCCESS) return EffectResult::kOk;
    {
        // 词条 319：异常没落地（免疫、转化）同样算未触发，走次免分支。
        const auto r = g_core->apply_anomaly_checked(ctx, target, args.int_args[2],
            random_anomaly_duration(), owner, 100, ChanceSource::Skill);
        if (anomaly_triggered(r)) return EffectResult::kOk;
    }
    ctx->grant_immunity(owner, ImmunityType::ANOMALY, coverage_all(),
                        /*anomaly_mask=*/0, /*duration_rounds=*/0, /*source_id=*/0,
                        /*soul_immunity=*/false, EffectScope::ON_STAGE,
                        /*counts=*/args.int_args[3], /*source_effect_id=*/1399);
    return EffectResult::kOk;
}

// ── 1751 —— 获得带亡语的护盾：消失时造成{1}固伤 + {2}%令对手{3} ──
// 普通来源盾（priority 0），亡语监听 EVENT_SHIELD_BROKEN（source_id 匹配）。
EffectResult effect_1751_shield_with_deathrattle(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 6) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int shield = args.int_args[2];
    const int dmg = args.int_args[3];
    const int chance = args.int_args[4];
    const int anomaly = args.int_args[5];
    if (shield <= 0) {
        return EffectResult::kOk;
    }
    const int source = 175100 + owner;
    ctx->getPet(owner).shield_bank_.add(/*priority=*/0, shield, source, /*duration=*/0);
    self_shield::expire_on_leave(ctx, owner, 1751, source);
    if (g_core) {
        limited_skill::watch(ctx, owner, 1751, EventType::EVENT_SHIELD_BROKEN,
            WatcherScope::ON_STAGE, 0,
            [owner, dmg, chance, anomaly, source](BattleContext* wctx, const BattleEvent& ev) {
                if (ev.target != owner) return false;
                if (!wctx) {
                    return false;
                }
                // 只认本来源的盾清空，结算后由 watch 注销。
                if (wctx->getPet(owner).shield_bank_.quantity_of(source) > 0
                    && wctx->getPet(owner).shield_bank_.total() > 0) {
                    return false;   // 还有别的盾在（含自己的没破）→ 不结算
                }
                if (!g_core || !g_core->fixed_damage) {
                    return false;
                }
                g_core->fixed_damage(wctx, 1 - owner, dmg);
                // 0 也是有效异常（34075 麻痹）。概率交给施加原语，保留抗性与反弹。
                if (is_valid_abnormal_status_id(anomaly) && g_core->apply_anomaly_checked) {
                    g_core->apply_anomaly_checked(wctx, 1 - owner, anomaly, random_anomaly_duration(),
                                                  owner, chance, ChanceSource::Skill);
                }
                return true;
            });
    }
    return EffectResult::kOk;
}

//
// 不重新施加，不再过免疫、反弹或抗性。已存在更长的同类状态时不缩短。
EffectResult effect_2117_convert_anomaly(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 4 || !g_core) {
        return EffectResult::kOk;
    }
    const int target = args.int_args[1];
    const int from = args.int_args[2], to = args.int_args[3];
    if (!is_valid_abnormal_status_id(from) || !is_valid_abnormal_status_id(to) || from == to) {
        return EffectResult::kOk;
    }
    const int end = g_core->get_abnormal_status_end_round(ctx, target, from);
    if (end > ctx->roundCount) {
        const int prior = g_core->get_abnormal_status_end_round(ctx, target, to);
        g_core->set_abnormal_status_end_round(ctx, target, from, 0);
        g_core->set_abnormal_status_end_round(ctx, target, to, std::max(prior, end));
    }
    return EffectResult::kOk;
}

// ── 2262 —— 对手泪 > 自身水：再获得等于泪数的永恒之水（水月幽溟）──
EffectResult effect_2262_sync_water(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 1) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    const int tears = nutao_tears(ctx, owner);
    const int water = nutao_pub_get(ctx->plugin_storage, kNutaoPubWater + owner);
    if (tears <= water) {
        return EffectResult::kOk;
    }
    // 沧岚 M2-4：1 水、3 泪加到 4 水，DES 353 满 8 锁定。
    const int total = std::min(8, water + tears);
    nutao_pub_set(ctx->plugin_storage, kNutaoPubWater + owner, total);
    if (total == 8) {
        nutao_pub_set(ctx->plugin_storage, kNutaoPubWaterLock + owner, total);
    }
    return EffectResult::kOk;
}

// ── 2263 —— 消耗自身护盾值：每{0}点 → 对手 2 回合冻伤 + 1 滴蚀砚之泪（王·澥宇浮岚）──
EffectResult effect_2263_consume_shield(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2 || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int per = args.int_count >= 3 && args.int_args[2] > 0 ? args.int_args[2] : 100;
    ElfPet& me = ctx->getPet(owner);
    const int total = me.shield_bank_.total();
    if (total <= 0) {
        return EffectResult::kOk;
    }
    int broken = 0;
    int consumed = 0;
    if (g_core->consume_shield) {
        consumed = g_core->consume_shield(ctx, owner, total, &broken);
    }
    if (consumed <= 0) {
        return EffectResult::kOk;
    }
    const int stacks = consumed / per;
    if (stacks <= 0) {
        return EffectResult::kOk;
    }
    if (g_core->apply_anomaly) {
        for (int i = 0; i < stacks; ++i) {
            g_core->apply_anomaly(ctx, target,
                                  static_cast<int>(AbnormalStatusId::Frostbite), 2, owner);
        }
    }
    nutao_add_tears(ctx, owner, stacks);
    return EffectResult::kOk;
}

// ── 2264 —— 第五：最大体力{0}%百分比伤害；每道水 1/8 转真伤；每滴泪 1/4 转吸取（王·浩露倾天）──
EffectResult effect_2264_haolou_qingtian(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2 || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int pct = args.int_count >= 3 ? args.int_args[2] : 0;
    const int max_hp = nutao_max_hp(ctx->getPet(owner));
    const int base = max_hp * pct / 100;
    if (base <= 0) {
        return EffectResult::kOk;
    }
    const int water = nutao_effective_water(ctx->plugin_storage, owner);
    const int tears = nutao_tears(ctx, owner);

    // 每道水将其中的 1/8 改为真实伤害；每滴泪再把两份各 1/4 从附加改为吸取。
    const int true_part = base * water / 8;
    const int true_drain = true_part * tears / 4;
    const int pink_part = base - true_part;
    const int pink_drain = pink_part * tears / 4;
    if (pink_part > pink_drain && g_core->deal_pink_damage) {
        g_core->deal_pink_damage(ctx, target, pink_part - pink_drain, DamageKind::PERCENT_VALUE, owner);
    }
    if (true_part > true_drain && g_core->deal_true_damage) {
        g_core->deal_true_damage(ctx, target, true_part - true_drain, owner);
    }
    (void)absorb_hp::take(ctx, owner, target, pink_drain, DamageKind::PERCENT_VALUE);
    (void)absorb_hp::take(ctx, owner, target, true_drain, DamageKind::TRUE_DMG);
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(581, effect_581_same_element);
SKILL_EFFECT(901, effect_901_break_then);
SKILL_EFFECT(1019, effect_1019_high_damage_seal);
SKILL_EFFECT(1082, effect_1082_low_damage_pink);
SKILL_EFFECT(1155, effect_1155_scaling_pink);
SKILL_EFFECT(1194, effect_1194_reverse_then_immune);
SKILL_EFFECT(1232, effect_1232_reverse_mirror);
SKILL_EFFECT(1326, effect_1326_buff_shield_double);
SKILL_EFFECT(1399, effect_1399_break_or_immune);
SKILL_EFFECT(1751, effect_1751_shield_with_deathrattle);
SKILL_EFFECT(2117, effect_2117_convert_anomaly);
SKILL_EFFECT(2262, effect_2262_sync_water);
SKILL_EFFECT(2263, effect_2263_consume_shield);
SKILL_EFFECT(2264, effect_2264_haolou_qingtian);
