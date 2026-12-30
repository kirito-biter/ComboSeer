// 2083。选择期路由见 tools/db_patches/add14_2083.sql，固有必中看选中招式。docs/add-14.md
#include "common.h"
namespace {
EffectResult mirror(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0], t = 1 - s, i = c->roundChoice[t][1];
    if (c->roundChoice[t][0] == 1 && i >= 0 && i < 5 && c->getPet(t).skills[i].must_hit)
        c->ws.preemptive_level[s] += 3;
    return EffectResult::kOk;
}
SKILL_EFFECT(2083, mirror);
} // namespace
