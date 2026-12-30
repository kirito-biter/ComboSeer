// Unity effectInfo 1702「自身主动切换下场后令己方下只精灵出战时…」。
// 以登场事件的换人成因为准，重施刷新。场景 8936。
#include "common.h"
#include "limited_skill.h"

namespace {

// ── 1702 —— 自身主动切换下场后令己方下只精灵出战时恢复{0}点体力 ──
// int_args = [owner, target, points]（args_num=1）。
EffectResult effect_1702_switch_heal(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1702, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 3, 1702, args,
                     "1702 布局=[owner,target,点数]");
    const int owner = args.int_args[0];
    const int points = args.int_args[2];
    EFFECT_ARG_GUARD(owner >= 0 && owner <= 1 && args.int_args[1] >= 0 && args.int_args[1] <= 1,
                     1702, args, "需要 owner/target ∈ {0,1}");
    EFFECT_ARG_GUARD(points > 0, 1702, args, "需要 点数 > 0");
    if (!g_core || !g_core->heal_amount) {
        return EffectResult::kOk;
    }
    limited_skill::on_active_switch(ctx, owner, 1702, [owner, points](BattleContext* c) {
        (void)g_core->heal_amount(c, owner, points);
    });
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(1702, effect_1702_switch_heal)
