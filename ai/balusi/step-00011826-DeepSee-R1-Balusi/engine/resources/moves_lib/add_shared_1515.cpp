// 1515 星尘电誓，上下限严格比较。官方下标映射与5相同，11702。
#include "common.h"
static EffectResult hpThreshold(BattleContext *c, const EffectArgs &a) {
    auto v = a.int_args;
    int s = v[0], hp = max_hp_of(c, 1 - s);
    if (hp > v[2])
        c->ws.damage_add_pct[s] += v[3];
    if (hp < v[4] && v[5] >= 0 && v[5] < 6) {
        constexpr int map[] = {0, 2, 1, 3, 4, 5};
        // 4911 M5-3，statByClientCode 读面板，断回合刚升的速度等级不计入。
        const int stat = c->getPet(s).numericalBase[static_cast<NumericalPropertyIndex>(map[v[5]])];
        g_core->deal_pink_damage(c, 1 - s, stat * v[6] / 100, DamageKind::PERCENT_VALUE, s);
    }
    return EffectResult::kOk;
}
SKILL_EFFECT(1515, hpThreshold)
