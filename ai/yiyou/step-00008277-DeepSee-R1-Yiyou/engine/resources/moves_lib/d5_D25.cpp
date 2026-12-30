#include <utils/sbs_rand.h>
#include "add09_carrier.h"
// D25 · 琉梦 4761 第五技「无觉之长梦 37930」缺失效果 2305、1756、805
//（夜跑 night-2，2026-09-28）
//
// 37930 链 = [2305, 1756, 805]、args [100, 8, 1, 2]：三条全为本文件。
// 4399 图鉴（无觉之长梦）："先制+3；必中；双方的此条效果本场战斗只能生效1次，若己方
// 存在希望之花则消耗自身全部体力并使己方的危机感+1，若己方的希望之花已被摧毁则使自身
// 获得10层魔王咒怨；消除对手回合类效果，消除成功则100%令对手睡眠，未触发或对手回合类
// 效果无法被消除则下1次对手使用的属性技能无效；消除对手能力提升状态，消除成功则令对手
// 随机2项技能PP值归零"。
//
// 2305 "双方的此条效果本场战斗只能生效1次，若己方存在希望之花则消耗自身全部体力并使
//   己方的危机感+1，若己方的希望之花已被摧毁则使自身获得10层魔王咒怨"：
//   - "希望之花存在" = 琉梦魂印 2386 的希望态槽（soulmark_storage[238691]，zha_liumeng
//     魂印侧写入）**存在**（含已成熟）；"已被摧毁" = 槽被抹（秒杀摧毁路径已清槽）；
//   - 消耗自身全部体力 = HP_CONSUME（与秒杀分开）；
//   - 获得 10 层魔王咒怨 = ensure_curse_wiring + add_curse_stacks_slot(+10)
//     （curse_stack.h 共享层，越 10 层自动授控制类免控票）；
//   - 危机感由 add17_hope.h 共享，按精灵保存。
//   - "双方的此条效果本场战斗只能生效1次"：双方共用 1 次。花已转成「希望」时两支都不成立，不生效。
// 1756（[100, 8, 1]）"消除对手回合类效果，消除成功则{0}%令对手{1}，未触发或对手回合类
//   效果无法被消除则下{2}次对手使用的属性技能无效"：
//   - 仅免断或断成功后异常未落地时封属。
// 805（[2]）"消除对手能力提升状态，消除成功则令对手随机{0}项技能PP值归零"：
//   - clear_stat_boosts > 0 才触发；随机不重复挑 pp>0 的槽走 pp_zero_slot 原语
//     （583 同款——清 PP 必走原语，直写绕过事件）。
//
// 场景回归：test/scenario/scenario_410_liumeng_4761_2305_1756_805.cpp。

#include "common.h"
#include "../add17_hope.h"
#include "../add17_common.h"

#include "../curse_stack.h"

namespace {

constexpr int kLiumengMarkId = 2386;             // 琉梦魂印（希望态宿主）
constexpr int kLiumengHopeSlotKey = 238691;      // 魂印侧希望态槽（2386*100+91）
constexpr int k2305OnceKey = 990230510;      // 2305 本场已生效旗标（双方共用）

int storage_int(BattleContext* ctx, int key) {
    const auto it = ctx->plugin_storage.find(key);
    return it == ctx->plugin_storage.end() ? 0 : any_int_or(it->second);
}

// ── 2305 —— 一次性：有希望之花 → 消耗自身体力；已摧毁 → 10 层魔王咒怨 ──
EffectResult effect_2305_once_flower_or_curse(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2 || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    if (storage_int(ctx, k2305OnceKey) != 0) {
        return EffectResult::kOk;   // 本场已生效过
    }
    // 定位己方琉梦（魂印 2386 载体）：希望态槽挂在其 soulmark_storage
    const int lm_slot = [&]() -> int {
        for (int slot = 0; slot < 6; ++slot) {
            const ElfPet& pet = ctx->seerRobot[owner].elfPets[slot];
            if (pet.soulMark.id == kLiumengMarkId) {
                return slot;
            }
        }
        return -1;
    }();
    if (lm_slot < 0) {
        return EffectResult::kOk;
    }
    auto& storage = ctx->seerRobot[owner].elfPets[lm_slot].soulmark_storage;
    if (const auto it = storage.find(hope17::matured); it != storage.end()) {
        return EffectResult::kOk;   // 花已转成「希望」：既不存在希望之花，也没有被摧毁
    }
    ctx->plugin_storage[k2305OnceKey] = 1;
    if (storage.count(kLiumengHopeSlotKey)) {
        // 耗尽体力不属于秒杀，不能触发花的被秒杀监听。
        storage[hope17::danger] = any_int_or(storage[hope17::danger]) + 1;
        ctx->getPet(owner).hp = 0;
        g_core->defeat_pet(ctx, owner, ctx->on_stage[owner], owner, DefeatCause::HP_CONSUME);
        return EffectResult::kOk;
    }
    // 希望之花已被摧毁 → 获得 10 层魔王咒怨（共享层；越 10 层授控制类免控票）
    ensure_curse_wiring(ctx, g_core);
    add_curse_stacks_slot(ctx, owner, lm_slot, /*delta=*/10);
    return EffectResult::kOk;
}

// ── 1756 —— 消回合成功{0}%令对手睡眠；未触发/无法消除 → 封对手{2}次属性技 ──
EffectResult effect_1756_break_sleep_seal(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 5 || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int chance = args.int_args[2];
    const int status = args.int_args[3];
    const int seal_count = args.int_args[4];
    if (owner < 0 || owner > 1 || target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    //
    // 1756 另写「或对手回合类效果无法被消除」，免断单独给补偿。无可断待真服。
    const auto broken=g_core->break_round_effects(ctx,target);
    if (broken==BreakResult::NO_EFFECTS) return EffectResult::kOk;
    if (broken==BreakResult::SUCCESS) {
        auto r=g_core->apply_anomaly_checked(ctx,target,status,random_anomaly_duration(),
                                              owner,chance,ChanceSource::Skill);
        if (anomaly_triggered(r)) return EffectResult::kOk;
    }
    // 未触发 或 对手回合类效果无法被消除（免断）→ 封属性技 {2} 次
    if (g_core->seal_skill) {
        g_core->seal_skill(ctx, /*source=*/owner, /*target=*/target, /*effect_id=*/1756,
                           /*attribute=*/true, /*attack=*/false, /*count=*/seal_count,
                           /*duration_rounds=*/0, /*penetrable=*/true,
                           /*source_slot=*/-1, EffectScope::ON_STAGE,
                           /*hit_invalid=*/false, /*chance_pct=*/100,
                           /*consumed_when_pierced=*/false);
    }
    return EffectResult::kOk;
}

// ── 805 —— 消除对手能力提升状态，消除成功则令对手随机{0}项技能PP值归零 ──
EffectResult effect_805_clear_then_pp_zero(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3 || !g_core || !g_core->clear_stat_boosts
        || !g_core->pp_zero_slot) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int count = args.int_args[2];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || count <= 0) {
        return EffectResult::kOk;
    }
    if (g_core->clear_stat_boosts(ctx, target) <= 0) {
        return EffectResult::kOk;   // 消除失败（无提升可清）
    }
    ElfPet& opp_pet = ctx->getPet(target);
    std::vector<int> candidates;
    for (int i = 0; i < static_cast<int>(opp_pet.skills.size()); ++i) {
        if (opp_pet.skills[static_cast<std::size_t>(i)].pp > 0) {
            candidates.push_back(i);
        }
    }
    for (int k = 0; k < count && !candidates.empty(); ++k) {
        const int pick = choose_skill_range(*ctx, 805, 0, owner, target, 0, static_cast<int>(candidates.size()) - 1);
        (void)g_core->pp_zero_slot(ctx, target, candidates[static_cast<std::size_t>(pick)],
                                   /*actor=*/owner);
        candidates.erase(candidates.begin() + pick);
    }
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(2305, effect_2305_once_flower_or_curse);
SKILL_EFFECT(1756, effect_1756_break_sleep_seal);
SKILL_EFFECT(805, effect_805_clear_then_pp_zero);
