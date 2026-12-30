#pragma once
// 3670 effect_icon 1710, effect_des 195/196. 记录的是生效回合，离场随宠清。
namespace pegasus66 {
constexpr int feather=2096195, crown=2096196;
inline bool active(BattleContext* c,int s,int key) {
    auto& m=c->getPet(s).on_stage_storage;
    return m.contains(key)&&any_int_or(m.at(key),-1)==c->roundCount;
}
}
