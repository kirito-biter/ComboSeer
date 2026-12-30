// D29 · 圣灵谱尼 5000 第五技「神灵救世光 31143」缺失效果 1240、1241
//（2026-09-29，分支 feat/d-D29）
//
// 31143 链 = [797, 1240, 1241]、args [3, 1, 3, 200, 2]：797=[3]（selection_seal.cpp 已接）、
//   1240=[1, 3]（本文件）、1241=[200, 2]（本文件）。
// 1240 未击败在击败判定时登记，下一次自身技能在技能效果时消耗，攻击、属性皆可。
//
// 1241 低半血翻倍。按术语一「吸血」，固抗与护罩只影响目标，不影响施放者的恢复。
// 旧 4399「下回合」及 1892 血差口径的分歧见 docs/fix-38a.md。
// 场景回归：test/scenario/scenario_450_puni_5000_1240_1241.cpp。

#include "common.h"
#include "../absorb.h"

namespace {

constexpr int k1240ChargesKeyBase  = 990124010;  // 1240 待触发次数（owner 侧）
constexpr int k1240ArmRoundKeyBase = 990124020;  // 1240 次数武装回合（owner 侧）
constexpr int k1240RiderArmedKeyBase = 990124030; // 1240 骑乘常驻节点已注册旗标（owner 侧）

int storage_int(BattleContext* ctx, int key) {
    const auto it = ctx->plugin_storage.find(key);
    return it == ctx->plugin_storage.end() ? 0 : any_int_or(it->second);
}

//
EffectResult effect_1240_rider_tick(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1240, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 2, 1240, args,
                     "1240 骑乘布局=[owner,denom]（int_count>=2）");
    const int owner = args.int_args[0];
    const int denom = args.int_args[1];
    if (owner < 0 || owner > 1 || denom <= 0 || !g_core || !g_core->deal_pink_damage) {
        return EffectResult::kOk;
    }
    const int charges = storage_int(ctx, k1240ChargesKeyBase + owner);
    if (charges <= 0) {
        return EffectResult::kOk;   // 无待触发次数
    }
    if (ctx->roundCount <= storage_int(ctx, k1240ArmRoundKeyBase + owner)) {
        return EffectResult::kOk;   // 武装当回合不触发（"下1次"，口径记档①）
    }
    const int target = 1 - owner;
    if (ctx->getPet(target).hp <= 0) {
        return EffectResult::kOk;   // 对手已倒：无附着点（次数保留）
    }
    const int amount = max_hp_of(ctx, owner) / denom;
    if (amount <= 0) {
        return EffectResult::kOk;
    }
    g_core->deal_pink_damage(ctx, target, amount, DamageKind::PERCENT_VALUE, owner);
    ctx->plugin_storage[k1240ChargesKeyBase + owner] = charges - 1;
    return EffectResult::kOk;
}

// ── 1240 武装 tick（AFTER_ACTION）：当回合未击败对手 → 挂次数 ──
EffectResult effect_1240_arm_tick(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1240, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 4, 1240, args,
                     "1240 武装布局=[owner,target,count,denom]（int_count>=4）");
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int count = args.int_args[2];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || count <= 0) {
        return EffectResult::kOk;
    }
    if (ctx->getPet(target).hp <= 0) {
        return EffectResult::kOk;   // 当回合已击败对手：不武装
    }
    ctx->plugin_storage[k1240ChargesKeyBase + owner] = count;   // 刷新不叠加（口径记档②）
    ctx->plugin_storage[k1240ArmRoundKeyBase + owner] = ctx->roundCount;
    return EffectResult::kOk;
}

// ── 1240 骑乘节点注册（不用 register_round_effect）──
// ⚠️ 效果桶同源去重键 = (source_id << 32) | effect_id，而 register_round_effect 固定
// source_id_ = effect_id → 武装节点（rounds=1，每次用技重挂）会**同键覆盖**骑乘节点
// （2026-09-29 场景 450 TD 抓到：骑乘永不执行）。骑乘只挂一次、无需参与去重，
// 故直接构 ContinuousEffect、source_id_ = 0（timed_bucket：无来源不参与去重）；
// valid_id 绑定照常——被断回合/切换作废与其它回合类效果同口径。
// ⚠️⚠️ Effect 构造第 6 参是 logic 函数指针（默认 nullptr，operator() 对空 logic 静默
// 不执行）——register_round_effect 显式传 fn，手抄注册必须同样传（第二次踩坑，同场景抓到）。
void register_1240_rider(BattleContext* ctx, State trigger, int owner, int denom, EffectFn fn) {
    Effect e(1240, 0, owner, /*rounds=*/999, EffectArgs(std::vector<int>{owner, denom}), fn);
    auto ce = std::make_unique<ContinuousEffect>(
        e, trigger, owner, /*rounds=*/999,
        ctx->round_effect_start_round(owner, 999, EffectWindowKind::InRounds));
    ce->source_id_ = 0;
    ctx->register_skill_effect(trigger, owner, std::move(ce));
}

// ── 1240 —— 当回合未击败对手则下{0}次自身技能附加自身最大体力1/{1}的百分比伤害 ──
EffectResult effect_1240_not_defeat_charge(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1240, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 4, 1240, args,
                     "1240 布局=[owner,target,count,denom]（int_count>=4）");
    const int owner = args.int_args[0];
    const int count = args.int_args[2];
    const int denom = args.int_args[3];
    if (owner < 0 || owner > 1 || count <= 0 || denom <= 0) {
        return EffectResult::kOk;
    }
    // 31143：阶段末的能量也可能击败目标。待本轮击败结算，再决定是否追加。
    // 每次上场、被断后都需要重新登记；旧节点与在场版本一同失效。
    auto& memo = ctx->getPet(owner).on_stage_storage;
    const int epoch = ctx->round_effect_valid_id[owner];
    auto& registered = memo[k1240RiderArmedKeyBase];
    if (!registered.has_value() || any_int_or(registered) != epoch) {
        registered = epoch;
        ctx->plugin_storage[k1240ChargesKeyBase + owner] = 0;
        for (State st : {State::BATTLE_FIRST_SKILL_EFFECT, State::BATTLE_SECOND_SKILL_EFFECT})
            register_1240_rider(ctx, st, owner, denom, &effect_1240_rider_tick);
    }
    const auto st = State::BATTLE_OPPONENT_DEFEAT_STATUS;
    Effect e(1240, 0, owner, 1, EffectArgs(std::vector<int>{owner, args.int_args[1], count, denom}),
             &effect_1240_arm_tick);
    auto ce = std::make_unique<ContinuousEffect>(e, st, owner, 1, ctx->roundCount);
    ce->source_id_ = 1240;
    ctx->register_skill_effect(st, owner, std::move(ce));
    return EffectResult::kOk;
}

// ── 1241 —— 吸取对手{0}点固定体力，自身体力低于1/{1}时吸取效果翻倍 ──
EffectResult effect_1241_flat_drain(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1241, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 4, 1241, args,
                     "1241 布局=[owner,target,amount,denom]（int_count>=4）");
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int amount = args.int_args[2];
    const int denom = args.int_args[3];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || amount <= 0 || denom <= 0
        || !g_core || !g_core->deal_pink_damage) {
        return EffectResult::kOk;
    }
    int drain = amount;
    if (ctx->getPet(owner).hp * denom < max_hp_of(ctx, owner)) {
        drain *= 2;   // 自身体力严格低于 1/denom → 翻倍（1397 同判）
    }
    (void)absorb_hp::take(ctx, owner, target, drain, DamageKind::FIXED);
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(1240, effect_1240_not_defeat_charge);
SKILL_EFFECT(1241, effect_1241_flat_drain);
