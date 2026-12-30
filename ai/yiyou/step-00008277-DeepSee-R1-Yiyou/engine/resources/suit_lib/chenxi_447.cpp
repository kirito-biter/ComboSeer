//
//
// 官方全文（equip.bytes desc；suit.bytes id=447）：
//   背包内所有精灵速度、体力+60，回合开始时若己方在场精灵不处于异常状态则当回合
//   忽略对手10点速度；己方在场精灵造成的攻击伤害提升10%且自身攻击后附加100点固定
//   伤害，体力高于1/2时效果翻倍；己方在场精灵受到的攻击伤害减少10%且对手攻击后
//   自身恢复100点体力，体力低于1/2时效果翻倍；（仅限赛尔与赛尔间对战）
//
// 拆解（数值部分走 custom_equip_stats 数据层，见 suit.cpp resolve_equipment）：
//   A 速度、体力+60          → 数据层 per_suit 行（不动效果）
//   B 忽略对手10点速度        → ROUND_START 节点：己方在场无异常 → ws.speed_ignore_points[对手] += 10
//   C 攻击伤害提升10%         → ATTACK_DAMAGE 节点：ws.damage_add_pct[己] += 10（加算通用增伤）；
//       体力>1/2 翻倍 → +20（结算时按当前体力判定）
//   D 自身攻击后附加100固伤    → 己方 AFTER_ACTION 节点（攻击技能命中，含 0 红）→ deal_pink_damage；
//       攻击方体力>1/2 → 200
//   E 受到的攻击伤害减少10%    → 伤害管线 REDUCE_PCT 常驻条目（TEAM，激活时装一次）；
//       受击方体力<1/2 → 20%
//   F 对手攻击后自身恢复100体力 → EVENT_ATTACK_RESOLVED 监听（actor==对手）→ heal_amount；
//       受击方存活才回，体力<1/2 → 200
//
// 「攻击后」= 红伤结算完成之后（时点一览.md「行动后」、晨曦之星战甲.md）：D/F 的翻倍都看
// 扣完红伤的体力，回血也在扣血之后（不会因满血溢出而白回）。时点桶只执行 mover 一侧，
// 所以主动的 D 用 AFTER_ACTION 桶，被动的 F 用公用信号 EVENT_ATTACK_RESOLVED（先 F 后 D）。
// 翻倍判定取**结算时**当前体力；边界（恰为 1/2）不翻倍（高于/低于的严格口径）。
// 生命周期：全部 TEAM 常驻（套装纪律，见 suit_reg.h）。

#include "common.h"

namespace {

constexpr int kSuitChenxi = 447;
constexpr int kNodeInstall = 0;   // early：装 E 管线条目 + F 监听器（幂等）
constexpr int kNodeRoundStart = 1;
constexpr int kNodeAtkDmg = 2;    // FIRST/SECOND_ATTACK_DAMAGE 共用函数，节点 id 不同

inline bool hp_above_half(const ElfPet& pet) {
    const int max_hp = resolve_pet_max_hp(pet);
    return max_hp > 0 && pet.hp * 2 > max_hp;
}
inline bool hp_below_half(const ElfPet& pet) {
    const int max_hp = resolve_pet_max_hp(pet);
    return max_hp <= 0 || pet.hp * 2 < max_hp;
}

// ── E + F 的安装节点（early，幂等）────────────────────────────────────
EffectResult chenxi_install(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    const int key = kSuitChenxi * 10 + owner;
    if (ctx->plugin_storage.count(key)) {
        return EffectResult::kOk;
    }
    ctx->plugin_storage[key] = true;

    // E：受到的攻击伤害减少 10%/20%（红伤；受击方体力<1/2 翻倍）。
    // MITIGATE 类别当前无抑制源（蚀砚之泪只设 BLOCK|DETECT 位）；若未来出现
    // MITIGATE 抑制，为守"套装不可屏蔽"口径需换非抑制类别（届时收口）。
    ctx->register_damage_effect(
        DamagePhase::REDUCE_PCT,
        owner,
        DamageEffectCategory::MITIGATE,
        [](BattleContext* pctx, int bucket_owner) {
            if (!pctx) {
                return;
            }
            const DamageSnapshot& damage = pctx->resolvedDamage;
            if (damage.defenderId != bucket_owner || !damage.isRed || damage.final <= 0) {
                return;   // 只减"受到的攻击伤害"（红伤）
            }
            ElfPet& defender = on_stage_pet(pctx, bucket_owner);
            const int reduce = hp_below_half(defender) ? 20 : 10;
            pctx->resolvedDamage.reduce_general(reduce);   // 官方点名的通用减伤，与同类相加（满 100% 归零）
        },
        EffectScope::TEAM
    );

    // F：对手攻击后回血（TEAM、永久；回复吃封回血/恢复修正，走 heal_amount 原语）。
    ctx->event_center_.register_watcher(
        EventType::EVENT_ATTACK_RESOLVED,
        owner,
        ctx->roundCount,
        /*duration_rounds=*/0,   // 永久（战斗结束 clear_all 清）
        /*once=*/false,
        [owner](BattleContext* wctx, const BattleEvent& ev) {
            if (!wctx || !g_core || ev.target != owner) {
                return;
            }
            ElfPet& defender = on_stage_pet(wctx, owner);
            if (defender.hp <= 0) {
                return;
            }
            g_core->heal_amount(wctx, owner, hp_below_half(defender) ? 200 : 100);
        },
        WatcherScope::TEAM,
        /*valid_id=*/0
    );
    return EffectResult::kOk;
}

// ── B：回合开始，己方在场无异常 → 忽略对手 10 点速度 ────────────────────
EffectResult chenxi_round_start(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    if (!ctx->has_any_active_abnormal_status(owner)) {
        ctx->ws.speed_ignore_points[1 - owner] += 10;
    }
    return EffectResult::kOk;
}

// ── C：己方造成攻击伤害提升 10%（体力>1/2 时 20%）——加算通用增伤槽 ─────
EffectResult chenxi_attack_damage(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    ElfPet& attacker = on_stage_pet(ctx, owner);
    ctx->ws.damage_add_pct[owner] += hp_above_half(attacker) ? 20 : 10;
    return EffectResult::kOk;
}

// ── D：己方攻击技能命中后附加 100 固伤（体力>1/2 时 200）─────────────────
EffectResult chenxi_after_action(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1
        || ctx->ws.skill_exec_result[owner] == SkillExecResult::SKILL_INVALID
        || ctx->ws.skill_type_view[owner] == static_cast<int>(SkillType::Attribute)) {
        return EffectResult::kOk;
    }
    ElfPet& attacker = on_stage_pet(ctx, owner);
    if (attacker.hp <= 0 || on_stage_pet(ctx, 1 - owner).hp <= 0) {
        return EffectResult::kOk;
    }
    g_core->deal_pink_damage(ctx, 1 - owner, hp_above_half(attacker) ? 200 : 100,
                             DamageKind::FIXED, owner);
    return EffectResult::kOk;
}

}  // namespace

// 注册：early 节点（安装）+ ROUND_START（速度忽略）+ 双方 ATTACK_DAMAGE（增伤）+ 双方 AFTER_ACTION（固伤）。
// ATTACK_DAMAGE / AFTER_ACTION 桶只跑 mover 一侧 → 己方攻击时两个节点只有一个会执行，恰好一次。
SUIT_PROGRAM(kSuitChenxi,
             SoulMarkNodeRef(State::BATTLE_ROUND_START, &chenxi_install,
                             /*once=*/false, /*early=*/true),
             SoulMarkNodeRef(State::BATTLE_ROUND_START, &chenxi_round_start),
             SoulMarkNodeRef(State::BATTLE_FIRST_ATTACK_DAMAGE, &chenxi_attack_damage),
             SoulMarkNodeRef(State::BATTLE_SECOND_ATTACK_DAMAGE, &chenxi_attack_damage),
             SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION, &chenxi_after_action),
             SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION, &chenxi_after_action))
