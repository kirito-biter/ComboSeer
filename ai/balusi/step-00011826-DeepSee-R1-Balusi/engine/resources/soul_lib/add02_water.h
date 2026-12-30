#pragma once
#include "../add02_marks.h"

// effect_icon 2533 / effect_des 552。原有 2574 门只知道目标一方，水印还要区分来源。
// 仅在真实指定发生时登记。对敌指定也能触发印记，取消只限同队支援。
inline bool add02_water_blocks(BattleContext *ctx, int source, int target) {
    auto &roster = five::ledger(ctx, 1 - source);
    if (roster.count(253301) && ctx->find_mark_in_roster(1 - source, 2533) >= 0)
        five::ledger(ctx, source)[253310 + five::Water] = ctx->roundCount + 5;
    return target == source && five::left(ctx, source, five::Water) > 0;
}
