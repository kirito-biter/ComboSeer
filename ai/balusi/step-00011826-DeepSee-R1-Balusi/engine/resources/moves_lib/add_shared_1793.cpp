//
#include "next_attack_36.h"
#include <primitives/add02_skill_heal.h>

namespace {
// 受击回调在技能桶外，查受术方的同一张票，其余仍走旧族的槽。
void restore(BattleContext* c, int owner, int amount) {
    const int foe = 1 - owner;
    if (auto denominator = skill_heal::restriction(c, owner)) {
        if (*denominator > 0 && c->getPet(owner).hp > 0)
            g_core->deal_pink_damage(c, owner, amount / *denominator, DamageKind::PERCENT_VALUE, foe);
        return;
    }
    const auto& slots = c->getPet(foe).on_stage_storage;
    for (int mode : {skill_heal::convert, skill_heal::deny}) {
        const auto it = slots.find(skill_heal::key + mode);
        if (it == slots.end()) continue;
        const auto* block = std::any_cast<skill_heal::Block>(&it->second);
        if (!block || block->round != c->roundCount ||
            block->epoch != c->round_effect_valid_id[foe] ||
            block->target_epoch != c->watcher_valid_id[owner]) continue;
        if (block->denom > 0 && c->getPet(owner).hp > 0)
            g_core->deal_pink_damage(c, owner, amount / block->denom, DamageKind::PERCENT_VALUE, foe);
        return;
    }
    g_core->heal_amount(c, owner, amount);
}

EffectResult recover(BattleContext* ctx, const EffectArgs& a) {
    EFFECT_ARG_GUARD(ctx && a.int_args && a.int_count >= 4, 1793, a, "owner target 次数 阈值");
    const int owner = a.int_args[0], limit = a.int_args[3];
    EFFECT_ARG_GUARD((owner == 0 || owner == 1) && a.int_args[2] > 0 && g_core &&
                     g_core->heal_amount && g_core->deal_pink_damage, 1793, a, "需要在场方、正次数和恢复原语");
    auto& store = ctx->getPet(owner).on_stage_storage;
    store[1793] = a.int_args[2];
    limited_skill::watch(ctx, owner, 1793, EventType::EVENT_TAKE_DAMAGE, WatcherScope::ON_STAGE, 0,
        [owner, limit, epoch = ctx->watcher_valid_id[owner]](BattleContext* c, const BattleEvent& e) {
            if (epoch != c->watcher_valid_id[owner]) return true;
            const int amount = next_attack::taken(c, owner, e);
            if (!amount) return false;
            auto& pet = c->getPet(owner);
            auto& count = pet.on_stage_storage.at(1793);
            const int left = std::any_cast<int>(count) - 1;
            if (left) count = left;
            else pet.on_stage_storage.erase(1793);
            // 此时仍在判死前。正常恢复原语允许零血，拒绝已判死、封疗，处理减疗。
            if (amount > limit)
                restore(c, owner, pet.numericalBase[NumericalPropertyIndex::HP]);
            return left == 0;
        });
    if (auto it = store.find(855); it != store.end())
        next_attack::arm_reflect(ctx, owner, std::any_cast<int>(it->second));
    return EffectResult::kOk;
}
} // namespace
SKILL_EFFECT(1793, recover)
