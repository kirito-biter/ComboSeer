#pragma once
#include "limited_skill.h"

// 词条 356、463。只移除本次在场给「自身」的指定盾源，保留队友的盾。
// 离场不触发破盾。接替者登场时再处理原槽，避免清到新宠的同号盾。
namespace self_shield {
//
// 仅供实测会按来源更新的技能调用，普通叠加和破盾触发不走这里。
inline void renew(ShieldBank& bank, int source, int amount) {
    if (bank.quantity_of(source) > 0) bank.refresh_source(source, amount);
    else bank.add(0, amount, source, 0);
}
inline void expire_on_leave(BattleContext* ctx, int owner, int effect, int source,
                            bool hood = false) {
    limited_skill::watch(ctx, owner, effect, EventType::EVENT_ENTER_STAGE, WatcherScope::TEAM, 0,
        [owner, slot = ctx->on_stage[owner], source, hood](BattleContext* c, const BattleEvent& e) {
            if (e.actor != owner) return false;
            auto& pet = c->seerRobot[owner].elfPets[slot];
            if (hood) pet.hood_bank_.erase_source(source);
            else pet.shield_bank_.erase_source(source);
            return true;
        });
}
} // namespace self_shield
