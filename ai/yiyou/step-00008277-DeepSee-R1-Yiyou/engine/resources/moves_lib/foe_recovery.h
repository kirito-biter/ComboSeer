#pragma once
#include "foe_bound.h"
#include "limited_skill.h"

namespace foe_bound {
//
// 登场数据随换下清空。断回合和自然到期只撤销本招的份额，保留其他增减疗。
inline void clear_reduction(BattleContext* c, int target, int id) {
    auto& data = c->getPet(target).on_stage_storage;
    auto it = data.find(id);
    if (it == data.end()) return;
    c->heal_mod_pct[target] += std::any_cast<int>(it->second);
    data.erase(it);
}

inline void reduce_recovery(BattleContext* c, int target, int id, int n, int pct) {
    clear_reduction(c, target, id);
    c->getPet(target).on_stage_storage[id] = pct;
    c->heal_mod_pct[target] -= pct;
    // 沿用原窗口的截止时点。部分减疗在下一轮开始时复原，全额减疗在本轮末撤掉。
    const bool next = pct < 100;
    const auto phase = next ? State::BATTLE_ROUND_START : State::BATTLE_ROUND_END;
    const int ticks = n + int(next);
    round(c, 1 - target, phase, id, ticks, c->roundCount,
        {target, id, c->roundCount + ticks - 1},
        [](BattleContext* b, const EffectArgs& a) {
            const auto* v = a.int_args;
            if (b->roundCount == v[2]) {
                clear_reduction(b, v[0], v[1]);
                limited_skill::cancel(b, v[0], v[1], EventType::EVENT_BREAK);
            }
            return EffectResult::kOk;
        });
    limited_skill::watch(c, target, id, EventType::EVENT_BREAK, WatcherScope::ON_STAGE,
        ticks, [target, id, epoch = c->round_effect_valid_id[target]](BattleContext* b, const BattleEvent& e) {
            if (e.target != target || b->round_effect_valid_id[target] == epoch) return false;
            clear_reduction(b, target, id);
            return true;
        });
}
} // namespace foe_bound
