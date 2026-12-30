//
// 零威力攻击用反弹量决定红伤；自带基础威力的载体保留本体伤害和独立反弹。
#include "swarm66A_counter.h"
#include "common.h"

#include <numerical-calculation/calculation.h>
#include <primitives/battle_primitives.h>

namespace {

constexpr int k929AuditBase = 1092900000;   // 10^9 + 929×10^4

inline int audit_key(int owner, int slot) { return k929AuditBase + owner * 16 + slot; }

int storage_int_local(BattleContext* ctx, int key, int def = 0) {
    const auto it = ctx->plugin_storage.find(key);
    if (it == ctx->plugin_storage.end()) {
        return def;
    }
    const int* v = std::any_cast<int>(&it->second);
    return v ? *v : def;
}

void set_storage_int_local(BattleContext* ctx, int key, int value) {
    ctx->plugin_storage[key] = value;
}

}  // namespace

// ═══════════════════════════════════════════════════════════════════════════
// 929 —— 反弹{0}倍的伤害给对手并使自身恢复等量体力
// 行参布局 [owner, opp, mult]（args_num=1，loader 注入 owner/target 前缀 + 行参原序）。
EffectResult effect_929_reflect_round_taken(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 929, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 3, 929, args,
                     "929 布局=[owner,opp,mult]");
    const int owner = args.int_args[0];
    const int opp = args.int_args[1];
    const int mult = args.int_args[2];
    EFFECT_ARG_GUARD(owner >= 0 && owner <= 1 && opp >= 0 && opp <= 1 && owner != opp, 929,
                     args, "需要 owner/opp ∈ {0,1}");
    set_storage_int_local(ctx, audit_key(owner, 8),
                          storage_int_local(ctx, audit_key(owner, 8), 0) + 1);
    if (mult <= 0) {
        // 行参在位即消费：显式 0/负倍率 = 关闸档，不弹不回（全库 {0} ∈ {1,2}，防御档）。
        set_storage_int_local(ctx, audit_key(owner, 9), 1);
        return EffectResult::kOk;
    }
    // 生存门：对手已倒 → 整条跳过（K422/K440/K441 口径）。
    if (ctx->getPet(opp).hp <= 0) {
        set_storage_int_local(ctx, audit_key(owner, 9), 2);
        return EffectResult::kOk;
    }
    if (!g_core || !g_core->deal_pink_damage || !g_core->heal_amount) {
        set_storage_int_local(ctx, audit_key(owner, 9), 3);
        return EffectResult::kOk;
    }
    // 查询面一等公民读取（本回合被攻击实扣累计；回合初 ws.reset() 已清零）。
    const auto* attack = add05::selected(ctx,owner);
    const bool rewrite = attack && attack->type!=SkillType::Attribute && attack->power==0;
    const int taken = rewrite ? counter66::received(ctx,owner) : ctx->ws.round_taken_attack_damage[owner];
    set_storage_int_local(ctx, audit_key(owner, 0), mult);
    set_storage_int_local(ctx, audit_key(owner, 1), taken);
    // ×{0} 倍数乘区：checked_pct_mul(value, pct) = value×(100+pct)/100 → ×N 用 N×100-100。
    // 全库 {0}∈{1,2} → pct ∈ {0,100}；溢出响亮报错（场景堆超大 HP 当场 throw 的口径）。
    const int reflect = checked_pct_mul(taken, mult * 100 - 100, "929 反弹倍率乘区");
    set_storage_int_local(ctx, audit_key(owner, 2), reflect);
    if (rewrite) counter66::arm(ctx,owner,reflect);
    if (reflect > 0) {
        if (!rewrite) (void)g_core->deal_pink_damage(ctx, opp, reflect, DamageKind::FIXED, owner);
        // 回复等量 = 弹回量（与弹回是否落地解耦——坑集 §9 drain 同款引擎语义，头注记档）；
        // 实落地净差记审计（封回血/恢复修正/满血钳制时 < reflect，场景据此精确断言）。
        const int hp_before = ctx->getPet(owner).hp;
        (void)g_core->heal_amount(ctx, owner, reflect);
        set_storage_int_local(ctx, audit_key(owner, 3), ctx->getPet(owner).hp - hp_before);
    } else {
        // 如实「弹回 0、回复 0」档：taken=0（本回合没被攻击打掉血）——记档不造兜底。
        set_storage_int_local(ctx, audit_key(owner, 2), 0);
        set_storage_int_local(ctx, audit_key(owner, 3), 0);
    }
    set_storage_int_local(ctx, audit_key(owner, 9), 0);
    return EffectResult::kOk;
}

SKILL_EFFECT(929, effect_929_reflect_round_taken)
