#pragma once
#include <fsm/battleContext.h>
#include <any>

// 回合开始效果先制，和技能选择的先制等级分别计算。
namespace round_start_order {
inline constexpr int key = 4816190;
inline int priority(const BattleContext& c,int side) {
    const auto it=c.plugin_storage.find(key+side);
    if(it==c.plugin_storage.end())return 0;
    const auto* value=std::any_cast<int>(&it->second);
    return value?*value:0;
}
}

