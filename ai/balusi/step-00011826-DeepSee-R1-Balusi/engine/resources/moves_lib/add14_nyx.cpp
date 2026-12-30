// 2037。按六项分别求差，触发门槛看双方绝对段数。docs/add-14.md
#include "common.h"
namespace {
// 抑制对手造成的粉伤，施放方的回合被断后即时失效。不能挂在对手的免疫票上。
STATE_DISPLAY(4329010, "幕下禁止粉伤", "int")
STATE_DISPLAY(4329011, "幕下禁止粉伤版本", "int")
EffectResult stopPink(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0];
    c->getPet(s).on_stage_storage[4329010] = c->roundCount + 1;
    return EffectResult::kOk;
}
EffectResult night(BattleContext *c, const EffectArgs &a) {
    auto p = a.int_args;
    int s = p[0], t = p[1], sum = 0, gap = 0;
    for (int i = 0; i < 6; ++i) {
        int x = c->ability_levels[s][i], y = c->ability_levels[t][i];
        sum += std::abs(x) + std::abs(y);
        gap += std::abs(x - y);
    }
    if (sum <= p[2] && gap)
        g_core->deal_true_damage(c, t, gap * p[3], s);
    if (sum > p[4]) {
        auto &v = c->getPet(s).on_stage_storage[4329001];
        if (any_int_or(v) > c->roundCount) {
            auto &mem = c->getPet(s).on_stage_storage;
            int start = register_round_effect(c, State::BATTLE_ROUND_START, s, 2037, 3, {s}, stopPink);
            if (!mem.count(4329010)) {
                c->register_pink_damage_effect(
                    PinkDamagePhase::REDUCE_EXTRA, s, [](BattleContext *b, int side) {
                        auto &m = b->getPet(side).on_stage_storage;
                        if (b->resolvedPink.actor == 1 - side &&
                            any_int_or(m[4329010]) == b->roundCount + 1 &&
                            any_int_or(m[4329011]) == b->round_effect_valid_id[side])
                            b->resolvedPink.final = 0;
                    });
            }
            mem[4329010] = start + 1;
            mem[4329011] = c->round_effect_valid_id[s];
        } else
            v = c->roundCount + 3;
    }
    return EffectResult::kOk;
}
SKILL_EFFECT(2037, night);
} // namespace
