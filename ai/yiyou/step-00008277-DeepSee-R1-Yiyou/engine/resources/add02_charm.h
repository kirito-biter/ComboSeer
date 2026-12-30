#pragma once
// effect_des 297，复用引擎用后消费的全技能替换。
namespace charm02 {
inline void apply(BattleContext *c, int s) {
    auto &p = c->getPet(s);
    for (int j = 0; j < 5; j++)
        if (p.skills[j].id == 13749) {
            c->pending_skill_replacement[1 - s] = {true, s, j};
            return;
        }
    c->pending_skill_replacement[1 - s] = {true, s, -13749};
}
} // namespace charm02
