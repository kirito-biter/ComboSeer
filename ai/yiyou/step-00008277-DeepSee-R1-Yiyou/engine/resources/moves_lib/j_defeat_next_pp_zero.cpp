#include <utils/sbs_rand.h>
// J 组 J198 · 击败→下只随机PP归零族 —— 1 宏/9 载体（2026-10-22）
//
// 家族语义（effect_info 模板即权威）：
//   1663 [1] 当回合击败对手则令对手下只登场精灵随机{0}个技能PP值归零
//
// 只监听施放当回合的击败，确认击败后才等对方下一次登场。
// 场景回归：test/scenario/scenario_5210_defeat_next_pp_zero.cpp（号段 5210-5219）。

#include "common.h"
#include "limited_skill.h"

#include <primitives/battle_primitives.h>

#include <numeric>
#include <vector>

namespace {

constexpr int k1663PendingBase = 990166300;   // +side：待生效清零槽数
constexpr int k1663AuditBase = 990166301;     // +side：本次实际清零槽数

// ── 1663 —— 当回合击败对手则令对手下只登场精灵随机{0}个技能PP值归零 ──
// int_args = [owner, target, 槽数]（args_num=1）。
EffectResult effect_1663_defeat_next_pp_zero(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1663, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 3, 1663, args,
                     "1663 布局=[owner,target,槽数]");
    const int self = args.int_args[0];
    const int opp = args.int_args[1];
    const int count = args.int_args[2];
    EFFECT_ARG_GUARD(self >= 0 && self <= 1 && opp >= 0 && opp <= 1 && self != opp,
                     1663, args, "需要 owner/target ∈ {0,1}");
    EFFECT_ARG_GUARD(count > 0, 1663, args, "需要 槽数 > 0");

    limited_skill::watch(ctx, self, 1663, EventType::EVENT_DEATH, WatcherScope::ON_STAGE, 1,
        [self, opp, count](BattleContext* b, const BattleEvent& death) {
            if (death.target != opp || death.actor != self) return false;
            b->plugin_storage[k1663PendingBase + opp] = count;
            limited_skill::watch(b, self, 1663, EventType::EVENT_ENTER_STAGE, WatcherScope::TEAM, 0,
                [self, opp, count](BattleContext* c, const BattleEvent& ev) {
                    if (ev.actor != opp) return false;
                    c->plugin_storage[k1663PendingBase + opp] = 0;
                    if (!g_core || !g_core->pp_zero_slot) return true;
                    const int slots = static_cast<int>(c->getPet(opp).skills.size());
                    if (slots <= 0) {
                        return true;
                    }
                    std::vector<int> idx(static_cast<std::size_t>(slots));
                    std::iota(idx.begin(), idx.end(), 0);
                    const int n = std::min(count, slots);
                    int landed = 0;
                    for (int i = 0; i < n; ++i) {
                        const int j = choose_skill_range(*c, 1663, 0, self, opp, i, slots - 1, ChanceSingleton::SkipDraw);
                        std::swap(idx[static_cast<std::size_t>(i)],
                                  idx[static_cast<std::size_t>(j)]);
                        if (g_core->pp_zero_slot(c, opp, idx[static_cast<std::size_t>(i)], self)
                            == PpReduceResult::SUCCESS) {
                            ++landed;
                        }
                    }
                    c->plugin_storage[k1663AuditBase + opp] = landed;
                    return true;
                });
            return true;
        });
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(1663, effect_1663_defeat_next_pp_zero)
