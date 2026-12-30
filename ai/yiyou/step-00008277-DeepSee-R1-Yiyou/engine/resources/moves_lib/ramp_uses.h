#pragma once
#include "common.h"

// 使用即计数，无效也算。1163、1366 按本次在场，1574 保持原有的按槽跨场累计。
inline std::any& ramp_count(BattleContext* c, int side, int id) {
    auto& pet = c->getPet(side);
    if (id == 1574) return pet.soulmark_storage[1574000 + c->executing_skill_slot(side)];
    return pet.on_stage_storage[id];
}
inline void watch_ramp_uses(BattleContext* ctx, int owner, int, int id) {
    const int key = 990116300 + 2 * id + owner;
    if (!ctx->plugin_storage.emplace(key, true).second) return;
    ctx->event_center_.register_watcher(EventType::EVENT_SKILL_USED, owner, ctx->roundCount, 0, false,
        [owner, id](BattleContext* c, const BattleEvent& e) {
            if (e.actor != owner) return;
            auto& pet = c->getPet(owner);
            for (const auto& move : pet.skills) {
                if (move.id != e.skill_id) continue;
                for (const auto& rec : move.rawEffectRecords) {
                    if (rec.effect_id != id) continue;
                    auto& uses = ramp_count(c, owner, id);
                    uses = any_int_or(uses) + 1;
                    return;
                }
            }
        }, WatcherScope::TEAM, 0, id, BattleCallbackCopy::Audited);
}
