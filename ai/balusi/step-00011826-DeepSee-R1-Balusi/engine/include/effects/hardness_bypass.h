#pragma once
#include <fsm/battleContext.h>

// 晚于坚硬结算的变威力，只穿本次攻击。用技能序号限定，不能跨到同回合的额外行动。
namespace hardness_bypass {
constexpr int key = 990210830;

inline void grant(BattleContext* c, int attacker) {
    c->getPet(attacker).on_stage_storage[key] = c->skill_use_seq[attacker];
}

inline bool active(BattleContext* c, int attacker) {
    if (attacker < 0 || attacker > 1) return false;
    const auto& state = c->getPet(attacker).on_stage_storage;
    const auto it = state.find(key);
    if (it == state.end()) return false;
    const int* seq = std::any_cast<int>(&it->second);
    return seq && *seq == c->skill_use_seq[attacker];
}
}
