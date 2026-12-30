// 2548，effect_icon 2146，effect_des 568。参见 docs/add-20.md 和场景12000/12001。
// 只有第一段要求全雷。按落地结果分流，双方镜像各有独立次数与当回合状态。
#include "common.h"
#include "leichen_awakening.h"
#include "../absorb.h"
#include "../moves_lib/add09_carrier.h"

#include <primitives/battle_primitives.h>

#include "../leichen_runtime.h"
#include "../gaia_wudao_runtime.h"

namespace {

constexpr int kMarkId2548 = 2548;
constexpr int k4946 = 4946;
constexpr int kWiredKey = 992548000;    // +owner：watcher/管线接线旗（战斗级一次）
constexpr int kOnceKey = 992548002;     // +owner：④ 每场限 1
constexpr int kRiderArmKey = 992548004; // +owner：③ 攻击附加旗（值=武装回合）
constexpr int kRiderCntKey = 992548006; // +owner：③ 提升种数 N
constexpr int kPrioArmKey = 992548008;  // +owner：③ 先制臂旗（值=武装回合）
constexpr int kCapArmRoundKey = 992548010; // +owner：③ 减伤上限生效回合（-1=off）
constexpr int k2548AuditBase = 1025480000;

// 审计键跨度 32（K448 验收修正 2026-11-10）：全 K448 插件统一布局，防 slot 扩展段
// 与邻 owner 槽 0 相撞（旧 *16 布局 owner0-slot16 == owner1-slot0）。
inline int audit_key_of(int owner, int slot) { return k2548AuditBase + owner * 32 + slot; }

int st_int(BattleContext* c, int key, int def = 0) {
    const auto it = c->plugin_storage.find(key);
    return it == c->plugin_storage.end() ? def : leichen_int_or(it->second, def);
}
void st_set(BattleContext* c, int key, int v) { c->plugin_storage[key] = v; }
void st_bump(BattleContext* c, int key) { st_set(c, key, st_int(c, key, 0) + 1); }

// 宿主在场/场下与全雷名门（①场下 ②③④场上——按调用点各自判）。
bool holder2548_on_stage(BattleContext* c, int owner) {
    return c && owner >= 0 && owner <= 1 && c->on_stage[owner] >= 0
        && c->on_stage[owner] < 6 && c->getPet(owner).soulMark.id == kMarkId2548;
}
bool holder2548_off_stage(BattleContext* c, int owner) {
    if (!c || owner < 0 || owner > 1) {
        return false;
    }
    const int slot = c->find_pet_with_soulmark(owner, kMarkId2548);
    return slot >= 0 && slot != c->on_stage[owner];
}

int hp_pct_of(const ElfPet& pet) {
    const int max_hp = std::max(1, pet.numericalBase[NumericalPropertyIndex::HP]);
    return std::max(0, pet.hp * 100 / max_hp);
}

// ── ① watcher：对方概率附加，实际概率 < 自身体力% → 己方 +1 辰律 ─────────────
void wanshen_on_low_chance(BattleContext* c, int owner, const BattleEvent& ev) {
    if (!c || c->is_boss_challenge) {
        return;
    }
    // 场下 + 全雷名 + 对方执行（actor=对侧）。
    if (ev.actor != 1 - owner || !holder2548_off_stage(c, owner)) {
        return;
    }
    const int slot = c->find_pet_with_soulmark(owner, kMarkId2548);
    if (!leichen_all_named_lei(c->seerRobot[owner].elfPets[slot])) {
        return;
    }
    const auto& host = c->seerRobot[owner].elfPets[slot];
    if (host.hp <= 0 || ev.amount < 0 ||
        ev.amount * host.numericalBase[NumericalPropertyIndex::HP] >= host.hp * 100) {
        st_set(c, audit_key_of(owner, 15), 1);   // 概率不低于体力% → 不给辰律（如实档）
        return;
    }
    st_bump(c, audit_key_of(owner, 13));
    st_bump(c, audit_key_of(owner, 0));
    const int before = chenlv_of(c->plugin_storage, owner);
    chenlv_set(c->plugin_storage, owner, before + 1);
    if (before < 4) st_set(c, 992548014 + owner, c->roundCount);
    st_set(c, audit_key_of(owner, 15), 0);
}

// ── ② 行动后：使用攻击技 → 体%麻痹 / 未触发吸 70% / 免粉改汲取 ──────────────
void wanshen_on_skill_used(BattleContext* c, int owner) {
    if (!c || c->is_boss_challenge) {
        return;
    }
    if (!holder2548_on_stage(c, owner)) {
        return;
    }
    ElfPet& me = c->getPet(owner);
    if (!leichen_all_named_lei(me)) {
        return;
    }
    const int opp = 1 - owner;
    if (opp < 0 || opp > 1 || c->on_stage[opp] < 0 || c->on_stage[opp] >= 6) {
        return;
    }
    ElfPet& foe = c->getPet(opp);
    if (foe.hp <= 0) {
        return;   // 已倒不追发（151 同款存活门）
    }
    // 概率 = 自身体力百分比（概率闸门管道管辖）。
    const int chance = hp_pct_of(me);
    ApplyAnomalyResult r = ApplyAnomalyResult::INVALID_PARAM;
    if (g_core && g_core->apply_anomaly_checked) {
        r = g_core->apply_anomaly_checked(c, opp, static_cast<int>(AbnormalStatusId::Paralysis),
                                          /*duration=*/-1, owner, chance, ChanceSource::SoulMark);
    }
    st_set(c, audit_key_of(owner, 1), static_cast<int>(r));
    if (anomaly_triggered(r)) {
        return;
    }
    // 未触发 → 吸取对手 70% 体力（当前体力口径；PERCENT_VALUE 档）。
    const int amount = foe.hp * 70 / 100;
    if (amount <= 0) {
        return;
    }
    const auto taken = absorb_hp::take(c, owner, opp, amount, DamageKind::PERCENT_VALUE);
    st_set(c, audit_key_of(owner, 2), taken.lost);
    if (taken.immune) {
        // 对手免疫百分比伤害 → 改为汲取 70%。上面那次吸取已按应吸的量回过，这里只补真伤。
        const int before_true = foe.hp;
        (void)g_core->deal_true_damage(c, opp, amount, owner);
        st_set(c, audit_key_of(owner, 3), before_true - foe.hp);
    }
}

// ── ③ 攻击附加消费 watcher：当回合臂在位 → 70×N 固定伤害 ────────────────────
void wanshen_on_skill_used_rider(BattleContext* c, int owner) {
    if (!c || c->is_boss_challenge) {
        return;
    }
    if (st_int(c, kRiderArmKey + owner, -1) != c->roundCount) {
        return;   // 本回合无臂（对手有提升才武装）
    }
    if (!holder2548_on_stage(c, owner)) {
        return;
    }
    const int n = st_int(c, kRiderCntKey + owner, 0);
    const int amount = 70 * n;
    const int opp = 1 - owner;
    if (n <= 0 || amount <= 0 || c->getPet(opp).hp <= 0) {
        return;
    }
    if (g_core && g_core->deal_pink_damage) {
        (void)g_core->deal_pink_damage(c, opp, amount, DamageKind::FIXED, owner);
        st_bump(c, audit_key_of(owner, 4));
        st_set(c, audit_key_of(owner, 5), amount);
    }
}

// 等双方百分比减伤全部结算后再限制比例，避免后注册的减伤回调再次打折。
// 比例基数在点数减伤前取，保留上游增伤和独立乘区。
void wanshen_cap_install(BattleContext* ctx, int owner) {
    const int key = 992548012 + owner;   // 安装旗（战斗级一次；条件回调实时判）
    if (ctx->plugin_storage.count(key)) {
        return;
    }
    ctx->plugin_storage.emplace(key, 1);
    ctx->register_default_damage_effect(
        DamagePhase::REDUCE_FLAT, owner, DamageEffectCategory::AMP,
        [owner](BattleContext* c,int) {
            if(c->resolvedDamage.attackerId==owner && st_int(c,kCapArmRoundKey+owner,-1)==c->roundCount)
                st_set(c,992548020+owner,c->resolvedDamage.final);
        }, BattleCallbackCopy::Audited);
    ctx->register_default_damage_effect(
        DamagePhase::REDUCE_END, 1 - owner, DamageEffectCategory::MITIGATE,
        [owner](BattleContext* c, int /*bucket_owner*/) {
            if (!c) {
                return;
            }
            // 条件实时复检：本回合臂在（ROUND_START 判 N==0 才写；宿主下场后
            // ROUND_START 不再武装 → 旗过期即关，换宠失效由臂旗承载）。
            if (st_int(c, kCapArmRoundKey + owner, -1) != c->roundCount) {
                return;
            }
            DamageSnapshot& d = c->resolvedDamage;
            if (d.attackerId != owner || !d.isRed || d.base <= 0) {
                return;   // 只管"我打对手"的本次红伤（对手攻击时 attackerId≠我 → 跳过）
            }
            const int floor_amt = st_int(c,992548020+owner,d.base) * 70 / 100;
            if (d.final < floor_amt) {
                d.final = floor_amt;
                st_bump(c, audit_key_of(owner, 7));
            }
        });
}

}  // namespace

// ════════════════════ 节点体（SOUL_NODE 类型化）══════════════════════════
namespace {

// ── ENTER_EXIT_STAGE（ROSTER）：接线（①②③ watcher + 减伤上限条目）──────────
EffectResult wanshen_arm(BattleContext* ctx, const SoulNodeArgs& a) {
    if (!ctx || a.owner < 0 || a.owner > 1) {
        return EffectResult::kOk;
    }
    const int owner = a.owner;
    if (!ctx->plugin_storage.count(kWiredKey + owner)) {
        ctx->plugin_storage.emplace(kWiredKey + owner, 1);
        for (auto event : {EventType::EVENT_ANOMALY_ATTACH_LOW_CHANCE,
                           EventType::EVENT_ANOMALY_ATTACH_MID_CHANCE})
        ctx->event_center_.register_watcher(
            event, owner, ctx->roundCount, 0, false,
            [owner](BattleContext* c, const BattleEvent& ev) {
                wanshen_on_low_chance(c, owner, ev);
            },
            WatcherScope::TEAM);
        wanshen_cap_install(ctx, owner);
        leichen::arm(ctx, a);
    }
    return EffectResult::kOk;
}

// ── ROUND_START（STAGE）：③ 三分支 + 转化 ─────────────────────────────────
EffectResult wanshen_round_start(BattleContext* ctx, const SoulNodeArgs& a) {
    if (!ctx || a.owner < 0 || a.owner > 1 || !holder2548_on_stage(ctx, a.owner)) {
        return EffectResult::kOk;
    }
    const int owner = a.owner;
    if (ctx->is_boss_challenge) {
        return EffectResult::kOk;
    }
    ElfPet& me = ctx->getPet(owner);
    const int opp = 1 - owner;
    // N = 对手正提升种数。
    int kinds = 0;
    for (int i = 0; i < BattleContext::kAbilityLevelSlotCount; ++i) {
        if (ctx->ability_levels[opp][i] > 0) {
            ++kinds;
        }
    }
    if (kinds > 0) {
        st_set(ctx, kRiderArmKey + owner, ctx->roundCount);
        st_set(ctx, kRiderCntKey + owner, kinds);
        st_set(ctx, kCapArmRoundKey + owner, -1);   // 减伤上限分支关
    } else {
        st_set(ctx, kRiderArmKey + owner, -1);
        st_set(ctx, kPrioArmKey + owner, ctx->roundCount);
        st_set(ctx, kCapArmRoundKey + owner, ctx->roundCount);   // 减伤上限分支开
    }
    // 转化：场上（双侧在场、非己）存在点亮雷辰 → 源清零、并入己序、按 ㄣ 重排。
    int my_state = leichen_state_of(me);
    int taken = 0;
    int cleared_src = 0;
    for (int s = 0; s <= 1; ++s) {
        const int slot = ctx->on_stage[s];
        if (s == owner || slot < 0 || slot >= 6) {
            continue;
        }
        ElfPet& src = ctx->seerRobot[s].elfPets[slot];
        const int src_state = leichen_state_of(src);
        if (leichen_seq_len(src_state) <= 0) {
            continue;
        }
        taken += leichen_seq_len(src_state);
        ++cleared_src;
        leichen_set_state(src, kLeiChenResetState);
        // 并槽集（己方已亮 ∪ 源亮）。
        my_state |= leichen_bitmap(src_state);
    }
    if (taken > 0) {
        // "尽可能以 ㄣ 形连接"：把最终槽集按 ㄣ（1423）相对次序重排——任一子集的
        // 最大 ㄣ 对齐；满四颗时即完整 ㄣ（本回合末判定 → 觉醒）。
        int bitmap = leichen_bitmap(my_state);
        int seq = 0;
        int len = 0;
        for (int i = 0; i < kLeiChenSlotCount; ++i) {
            const int slot = kZhenAwakenOrders[0][i];
            if (bitmap & (1 << slot)) {
                seq |= (slot & 0x03) << (8 + 2 * len);
                ++len;
            }
        }
        leichen_set_state(me, bitmap | seq);
        st_set(ctx, audit_key_of(owner, 11), taken);
        st_set(ctx, audit_key_of(owner, 12), cleared_src);
    }
    return EffectResult::kOk;
}

// ── FIRST_MOVE_RIGHT（STAGE）：③ N==0 臂 → 选技为攻击才先制+1 ────────────────
EffectResult wanshen_move_right(BattleContext* ctx, const SoulNodeArgs& a) {
    if (!ctx || a.owner < 0 || a.owner > 1 || !holder2548_on_stage(ctx, a.owner)) {
        return EffectResult::kOk;
    }
    const int owner = a.owner;
    if (ctx->is_boss_challenge) {
        return EffectResult::kOk;
    }
    leichen::priority(ctx, a);
    if (st_int(ctx, kPrioArmKey + owner, -1) != ctx->roundCount) {
        return EffectResult::kOk;   // 本回合无先制臂（对手有提升）
    }
    // 选技类型门（roundChoice[owner][1] = 玩家点的槽位，battleContext.h:502-516）。
    const int chosen = ctx->roundChoice[owner][1];
    if (chosen < 0 || chosen >= 5) {
        return EffectResult::kOk;
    }
    const Skills& skill = ctx->getPet(owner).skills[static_cast<std::size_t>(chosen)];
    if (skill.type == SkillType::Attribute) {
        return EffectResult::kOk;   // 「攻击技能先制+1」——属性技不加
    }
    ctx->ws.preemptive_level[owner] += 1;
    st_bump(ctx, audit_key_of(owner, 6));
    return EffectResult::kOk;
}

// ── ROUND_END（STAGE）：④ 低体回满 + 消对手回合/护盾 + 4 颗 ㄣ 雷辰（每场限 1）──
EffectResult wanshen_round_end(BattleContext* ctx, const SoulNodeArgs& a) {
    if (!ctx || a.owner < 0 || a.owner > 1 || !holder2548_on_stage(ctx, a.owner)) {
        return EffectResult::kOk;
    }
    const int owner = a.owner;
    if (ctx->is_boss_challenge || ctx->plugin_storage.count(kOnceKey + owner)) {
        return EffectResult::kOk;
    }
    ElfPet& me = ctx->getPet(owner);
    const int max_hp = std::max(1, me.numericalBase[NumericalPropertyIndex::HP]);
    if (me.hp <= 0 || me.hp * 3 >= max_hp) {
        return EffectResult::kOk;   // 未低于 1/3
    }
    ctx->plugin_storage[kOnceKey + owner] = 1;   // 每场限 1（先扣额，防同回合重入）
    st_set(ctx, audit_key_of(owner, 8), 1);
    if (g_core && g_core->heal_amount) {
        const int before = me.hp;
        g_core->heal_amount(ctx, owner, max_hp);
        st_set(ctx, audit_key_of(owner, 9), me.hp - before);
    }
    const int opp = 1 - owner;
    if (g_core && g_core->break_round_effects) {
        (void)g_core->break_round_effects(ctx, opp);
    }
    if (g_core && g_core->consume_shield) {
        int broken = 0;
        const int consumed =
            g_core->consume_shield(ctx, opp, 1 << 30, &broken);
        st_set(ctx, audit_key_of(owner, 10), consumed);
    }
    // 获得 4 颗点亮雷辰，ㄣ 序（1423）——本回合末按词条 444 进入觉醒。
    int st = 0;
    for (int i = 0; i < kLeiChenSlotCount; ++i) {
        st = leichen_light_slot(st, kZhenAwakenOrders[0][i]);
    }
    leichen_set_state(me, st);
    return EffectResult::kOk;
}

}  // namespace

namespace {
// 144649_01 T8/T21：先扣红伤，吸取按剩余体力计算。使用级，技能无效也执行。
EffectResult after_attack(BattleContext* c, const SoulNodeArgs& a) {
    const int s = a.owner;
    if (c->ws.skill_used[s] && c->ws.skill_type_view[s] != int(SkillType::Attribute)) {
        wanshen_on_skill_used(c, s);
        wanshen_on_skill_used_rider(c, s);
    }
    return EffectResult::kOk;
}
EffectResult chen_end(BattleContext* c, const SoulNodeArgs& a) {
    const int side = a.owner, foe = 1-side;
    if (st_int(c,992548014+side,-1) == c->roundCount && !gaia_bench_target_locked(c,foe)) {
        st_set(c,992548014+side,-1);
        g_core->break_round_effects(c,foe);
        g_core->clear_stat_boosts(c,foe);
        g_core->apply_anomaly(c,foe,static_cast<int>(AbnormalStatusId::Paralysis),-1,side);
    }
    if (holder2548_on_stage(c, side)) return leichen::settle(c, a);
    return EffectResult::kOk;
}
}

SOUL_PROGRAM(kMarkId2548,
             {SOUL_NODE(State::BATTLE_OLD_ROUND_END_2, &chen_end, false, false, SoulScope::ROSTER, true),
              SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE, &wanshen_arm,
                        /*once=*/false, /*early=*/false, SoulScope::ROSTER,
                        /*boss_invalid=*/true),
              SOUL_NODE(State::BATTLE_ROUND_START, &wanshen_round_start,
                        /*once=*/false, /*early=*/false, SoulScope::STAGE,
                        /*boss_invalid=*/true),
              SOUL_NODE(State::BATTLE_FIRST_MOVE_RIGHT, &wanshen_move_right,
                        /*once=*/false, /*early=*/false, SoulScope::STAGE,
                        /*boss_invalid=*/true),
              SOUL_NODE(State::BATTLE_FIRST_AFTER_ACTION, &after_attack, false, false, SoulScope::STAGE, true),
              SOUL_NODE(State::BATTLE_SECOND_AFTER_ACTION, &after_attack, false, false, SoulScope::STAGE, true),
              SOUL_NODE(State::BATTLE_ROUND_END, &wanshen_round_end,
                        /*once=*/false, /*early=*/false, SoulScope::STAGE,
                        /*boss_invalid=*/true)});
