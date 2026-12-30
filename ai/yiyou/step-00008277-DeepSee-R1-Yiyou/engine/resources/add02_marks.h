#pragma once
// effect_des 549–553。队伍的到期回合存入首槽持久账，换宠保留。
namespace five {
enum Kind { Metal, Wood, Water, Rock };
inline bool host(BattleContext *c, int s) { return c->find_mark_in_roster(s, 2533) >= 0; }   // 在出战背包且未消逝
inline auto &ledger(BattleContext *c, int s) { return c->seerRobot[s].elfPets[0].soulmark_storage; }
inline int left(BattleContext *c, int s, int k) {
    auto &m = ledger(c, s);
    auto it = m.find(253310 + k);
    return it == m.end() ? 0 : std::max(0, any_int_or(it->second) - c->roundCount);
}
inline int total(BattleContext *c, bool turns = false) {
    int n = 0;
    for (int k = 0; k < 4; k++) {
        int a = left(c, 0, k), b = left(c, 1, k);
        n += turns ? a + b : int(a > 0) + int(b > 0);   // 两方各有同一种时算两个（Fight Lab）
    }
    return n;
}
// 登场判定「场上新增几种」只看种类，不分哪一方：场上已集齐四种时，后登场的不触发（Fight Lab《帝皇铠甲》伤害计算节）。
inline int kinds(BattleContext *c) {
    int n = 0;
    for (int k = 0; k < 4; k++) n += int(left(c, 0, k) + left(c, 1, k) > 0);
    return n;
}
// 2532 读取整场场下掉血，不以队中存在 2533 为前提。
inline void sample(BattleContext *c, int s) {
    auto &m = ledger(c, s);
    for (int j = 0; j < 6; j++) {
        auto &p = c->seerRobot[s].elfPets[j];
        int old = any_int_or(m[253330 + j], p.hp);
        if (j != c->on_stage[s] && old > p.hp && any_int_or(m[253340 + j]))
            m[253320] = any_int_or(m[253320]) + old - std::max(0, p.hp);
        m[253330 + j] = p.hp;
        m[253340 + j] = int(j != c->on_stage[s]);
    }
}
} // namespace five
