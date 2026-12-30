#pragma once
// effect_des 467/468，逆命跨场，荒古随被施加者，下场触发一次。
namespace ancient {
enum Key {
    Will = 242701,
    Awe, // 原用作施放者的层数，保留后续键编号
    Extra,
    Crit,
    Block,
    Half,
    End,
    Boost,
    Last,
    Heal,
    New,
    Fixed,
    Previous,
    HalfRound,
    Waiting
};
inline void will(ElfPet &p) {
    auto &v = p.soulmark_storage[Will];
    v = std::min(5, any_int_or(v) + 1);
}
constexpr int aweId = 468;
inline int layers(const ElfPet &p) {
    for (const auto &m : p.marks)
        if (m.id == aweId) return m.count;
    return 0;
}
inline void awe(BattleContext *c, int s, int n) {
    if (n <= 0) return;
    auto &target = c->getPet(1 - s);
    int extra = any_int_or(c->getPet(s).on_stage_storage[Extra]);
    add_mark(target.marks, aweId, "荒古之慑", std::min(5, layers(target) + n + extra));
}
} // namespace ancient
