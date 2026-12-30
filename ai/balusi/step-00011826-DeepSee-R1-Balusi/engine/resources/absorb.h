#pragma once
#include <primitives/absorb_hp.h>

// 插件侧吸取体力入口：固定点数传 FIXED，按比例传 PERCENT_VALUE，「汲取」传 TRUE_DMG。
// 用前先包含各库的 common.h（取 g_core）。recover 只给「仅恢复翻倍」一类用，缺省等于应吸的量。
namespace absorb_hp {
inline Result take(BattleContext* ctx, int actor, int target, int amount, DamageKind kind,
                   int recover = -1) {
    if (!ctx || !g_core || actor < 0 || actor > 1 || target != 1 - actor || amount <= 0) return {};
    return settle(ctx, target, recover < 0 ? amount : recover,
        [&] {
            if (kind == DamageKind::TRUE_DMG) g_core->deal_true_damage(ctx, target, amount, actor);
            else g_core->deal_pink_damage(ctx, target, amount, kind, actor);
        },
        [&](int n) { g_core->heal_amount(ctx, actor, n); });
}
}  // namespace absorb_hp
