#pragma once
#include "common.h"

// M1- T25、M26- T46：只清原持有者的魂印盾。与技能盾一样，离场不引发破盾。
// 回调跟随队伍，后续再次获得同源盾也能处理。
namespace soul_shield {
inline void expire_on_leave(BattleContext* ctx, int owner, int source) {
    const int slot = ctx->on_stage[owner];
    for (const auto& [id, w] : ctx->event_center_.watchers())
        if (w.owner == owner && w.source_effect_id == source && w.type == EventType::EVENT_ENTER_STAGE)
            return;
    ctx->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE, owner, ctx->roundCount, 0, false,
        [owner, slot, source](BattleContext* c, const BattleEvent& e) {
            if (e.actor == owner && c->prev_on_stage_slot[owner] == slot)
                c->seerRobot[owner].elfPets[slot].shield_bank_.erase_source(source);
        }, WatcherScope::TEAM, 0, source, BattleCallbackCopy::Audited);
}
}
