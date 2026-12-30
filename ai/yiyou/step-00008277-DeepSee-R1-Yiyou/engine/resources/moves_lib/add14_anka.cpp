// 1690 / 2323 与魂印共享本次登场状态。2324 按两种实际清除量合计。docs/add-14.md
#include "common.h"
namespace {
EffectResult heart(BattleContext *c, const EffectArgs &a) {
    c->getPet(a.int_args[0]).on_stage_storage[4219002] = a.int_args[2];
    return EffectResult::kOk;
}
EffectResult sun(BattleContext *c, const EffectArgs &a) {
    c->getPet(a.int_args[0]).on_stage_storage[4219001] = 1;
    return EffectResult::kOk;
}
EffectResult burn(BattleContext *c, const EffectArgs &a) {
    auto p = a.int_args;
    auto &b = c->getPet(p[1]);
    int n = b.shield_bank_.total() + b.hood_bank_.total(), rate = p[2];
    b.shield_bank_.clear();
    b.hood_bank_.clear();
    for (auto &m : b.skills)
        if (m.pp >= 0 && m.pp < m.maxPP)
            rate += p[3];
    if (n) {
        // 2324 是清除，仍要让持盾者结算“消失时”（如辰坤星魂 2030）。
        c->event_center_.emit(BattleEvent{EventType::EVENT_SHIELD_BROKEN, p[0], p[1], n});
        g_core->deal_pink_damage(c, p[1], n * rate / 100, DamageKind::PERCENT_VALUE, p[0]);
    }
    return EffectResult::kOk;
}
SKILL_EFFECT(1690, heart);
SKILL_EFFECT(2323, sun);
SKILL_EFFECT(2324, burn);
} // namespace
