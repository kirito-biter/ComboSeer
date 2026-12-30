// 2247 最后存活，选择时实时查其他槽，11702。
#include "common.h"
static EffectResult lastPriority(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0];
    for (int i = 0; i < 6; ++i)
        if (i != c->on_stage[s] && c->seerRobot[s].elfPets[i].hp > 0)
            return EffectResult::kOk;
    ++c->ws.preemptive_level[s];
    return EffectResult::kOk;
}
SKILL_EFFECT(2247, lastPriority)
