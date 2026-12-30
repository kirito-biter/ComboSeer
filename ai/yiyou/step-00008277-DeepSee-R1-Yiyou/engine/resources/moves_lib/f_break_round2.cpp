// F1 · 消回合成功族二批 —— 950×1 / 789×1 / 1036×2（2026-09-29，worktree ../agents/f1）
//
// E2（e_break_round.cpp）的姊妹批：同一家族形状——break_round_effects 返回
// SUCCESS（真的清掉了东西）才执行后续子句；NO_EFFECTS/IMMUNE 都不算成功。
//
// 950（args_num=1）"消除对手回合类效果，消除成功则对手{0}回合内攻击技能MISS"：
//   - MISS = 命中率压 0 的近似，字面同款先例 = 721（artemis_skills.cpp"后出手时使
//     对手下{0}回合攻击技能MISS"，ws.hit_rate_mod=0）。已知偏差记档（721 同款）：
//     ① hit_rate_mod 同时作用于属性技（官方只说攻击技）；② 必中技能绕过命中判定
//     （内核口径，skills.cpp 命中链必中早退）。
//   - "{0}回合内"含当回合（470 双写口径）：消除当回合立即写一次 hit_rate_mod=0
//     （先手消除 → 对手当回合攻击就 MISS）+ register_round_effect（InRounds 窗口，
//     后出手顺延由 round_effect_start_round 官方折算）在后续每回合 ROUND_START 补写
//     （ws 每回合 reset → 每回合重写）。
//   - 载体：鬼影千重阵 19626 [950,101]|[2,50]、死亡弥撒 19865 [950,633]|[2,…]。
// 789（args_num=1）"消除对手回合类效果，消除成功对手下{0}回合受到的伤害翻倍"：
//   - 直系先例 = effect_1010（batch_b_skills.cpp"消强成功→下{0}回合造成的伤害提高
//     {1}%"）：NextRounds 窗口 + ROUND_START tick 写 ws.damage_add_pct。789 只换
//     门槛（break SUCCESS）与比例（args_num=1 无比例参数 → 翻倍 = +100 固定）。
//   - 方向："对手**受到的**翻倍" = 己方**造成的**增伤（damage_add_pct[owner]），
//     不搞反。
//   - 载体：光辉之羽 17619 [789]|[1]。
// 1036（args_num=2）"消除对手回合类效果，消除成功则下{0}次攻击附加{1}点固定伤害"：
//   - 计数放当前精灵 on_stage_storage，命中攻击才消耗一次。
//   - "下{0}次"不含当次：watcher 注册于本次技能的 SKILL_EFFECT 桶，而本次攻击的
//     EVENT_HIT 已在 ON_SKILL_HIT 桶后 drain 完（mistike_skills.cpp 时点注释）→
//     天然不含当次，无需 1850 式 AFTER_ACTION 延后。
//   - "攻击"限定：EVENT_HIT 属性技也发（skills.cpp"属性技能也算命中"）→ 回调内
//     executed_skill_is_attack 复核。次数随离场清除，重施刷新。
//   - 载体：违·永恒之寂 19940 [1036,897]|[1,300,…]、极品乐淘淘 30320 [1036]|[1,300]。
//
// 前置三查（2026-09-29）：①内核无 950/789/1036 硬编码（grep src/、include/ 无命中）
// ②effect_meta 无该三 id 声明 ③全库无既有实现（无 SKILL_EFFECT(950/789/1036)）。
//
// 场景回归：test/scenario/scenario_610_break_round2.cpp。

#include "common.h"
#include "limited_skill.h"

namespace {

// ── 950 窗口 tick —— 每回合开始把对手命中率压 0（ws 每回合 reset → 每回合重写）──
EffectResult effect_950_miss_tick(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2) {
        return EffectResult::kOk;
    }
    const int opp = args.int_args[1];
    if (opp < 0 || opp > 1) {
        return EffectResult::kOk;
    }
    ctx->ws.hit_rate_mod[opp] = 0.0f;   // 对手本回合攻击必 MISS（721 同款近似）
    return EffectResult::kOk;
}

// ── 950 —— 消除对手回合类效果，消除成功则对手{0}回合内攻击技能MISS ──
EffectResult effect_950_break_then_miss_window(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core
        || !g_core->break_round_effects) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int opp = args.int_args[1];
    const int rounds = args.int_args[2];
    if (owner < 0 || owner > 1 || opp < 0 || opp > 1 || rounds <= 0) {
        return EffectResult::kOk;
    }
    if (g_core->break_round_effects(ctx, opp) != BreakResult::SUCCESS) {
        return EffectResult::kOk;   // 对手本来就没有回合类效果 → 子句不触发
    }
    // "{0}回合内"含当回合（470 双写口径）：当回合立即压 0（先手消除 → 对手当回合
    // 攻击即 MISS）；后续回合 ROUND_START tick 补写（InRounds 窗口，后出手顺延由
    // round_effect_start_round 折算——先手窗口 [R, R+{0})，tick 覆盖 R+1..）。
    // 即时命中修正也跟 68 一起被断，不能在图标消失后留到本轮结束。
    ctx->ws.count_round_slots(owner, -1);
    ctx->ws.hit_rate_mod[opp] = 0.0f;
    ctx->ws.count_round_slots(owner, 1);
    register_round_effect(ctx, State::BATTLE_ROUND_START, owner, 950, rounds,
                          {owner, opp}, &effect_950_miss_tick);
    return EffectResult::kOk;
}

// ── 789 窗口 tick —— ROUND_START 写"造成的伤害翻倍"（乘算；
//    ws 每回合 reset → 窗口内每回合重写一次）──
EffectResult effect_789_damage_up_tick(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 1) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    amp_extra(ctx, owner, 100);
    return EffectResult::kOk;
}

// ── 789 —— 消除对手回合类效果，消除成功对手下{0}回合受到的伤害翻倍 ──
EffectResult effect_789_break_then_damage_double(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core
        || !g_core->break_round_effects) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int opp = args.int_args[1];
    const int rounds = args.int_args[2];
    if (owner < 0 || owner > 1 || opp < 0 || opp > 1 || rounds <= 0) {
        return EffectResult::kOk;
    }
    if (g_core->break_round_effects(ctx, opp) != BreakResult::SUCCESS) {
        return EffectResult::kOk;   // 消除失败 → 不翻倍
    }
    //
    register_next_rounds_effect(ctx, State::BATTLE_ROUND_START, owner, 789, rounds,
                                {owner, opp}, &effect_789_damage_up_tick);
    return EffectResult::kOk;
}

// ── 1036 —— 消除对手回合类效果，消除成功则下{0}次攻击附加{1}点固定伤害 ──
EffectResult effect_1036_break_then_attack_fixed(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 4 || !g_core
        || !g_core->break_round_effects || !g_core->fixed_damage) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int opp = args.int_args[1];
    const int count = args.int_args[2];
    const int fixed = args.int_args[3];
    if (owner < 0 || owner > 1 || opp < 0 || opp > 1 || count <= 0 || fixed <= 0) {
        return EffectResult::kOk;
    }
    if (g_core->break_round_effects(ctx, opp) != BreakResult::SUCCESS) {
        return EffectResult::kOk;   // 消除失败 → 不武装计数
    }
    // 下 N 次攻击，不设任意回合上限；再次成功消除刷新次数和数值。
    constexpr int key = 990103600;
    ctx->getPet(owner).on_stage_storage[key] = count;
    limited_skill::watch(ctx, owner, 1036, EventType::EVENT_HIT, WatcherScope::ON_STAGE, 0,
        [owner, opp, fixed, key](BattleContext* c, const BattleEvent& ev) {
            if (ev.actor != owner || !executed_skill_is_attack(c, owner)) return false;
            auto& storage = c->getPet(owner).on_stage_storage;
            auto it = storage.find(key);
            if (it == storage.end()) return true;
            const int left = any_int_or(it->second);
            if (left <= 1) storage.erase(it);
            else it->second = left - 1;
            if (left > 0) g_core->fixed_damage(c, opp, fixed);
            return left <= 1;
        });
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(950, effect_950_break_then_miss_window)
SKILL_EFFECT(789, effect_789_break_then_damage_double)
SKILL_EFFECT(1036, effect_1036_break_then_attack_fixed)

STATE_DISPLAY(990103600, "攻击附加固伤剩余次数", "int")
